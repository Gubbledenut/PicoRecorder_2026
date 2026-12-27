// Original OpenPipe by Xulio Coira / OpenPipe Labs; see project README for credits.
#include "BleMidi.h"

#include <BLE.h>
#include <USBCDC.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <atomic>
#include <string.h>

#if !ARDUINO_USB_CDC_ON_BOOT
extern USBCDC usbSerial;
#endif

namespace {
constexpr char BLE_MIDI_NAME[] = "PicoRecorder S3";
constexpr char BLE_MIDI_SERVICE_UUID[] = "03B80E5A-EDE8-4B33-A751-6CE34EC4C700";
constexpr char BLE_MIDI_CHARACTERISTIC_UUID[] = "7772E5DB-3868-4112-A1A9-F2669D106BF3";

BLECharacteristic midiCharacteristic;
bool midiReady = false;
constexpr size_t BLE_MIDI_PACKET_MAX = 64;
constexpr size_t BLE_MIDI_QUEUE_DEPTH = 8;
constexpr size_t BLE_MIDI_SYSEX_MAX = 64;

struct BleMidiPacket {
  uint8_t length;
  uint8_t data[BLE_MIDI_PACKET_MAX];
};

QueueHandle_t bleMidiRxQueue = nullptr;
std::atomic<bool> bleMidiRxOverflow(false);
uint8_t incomingSysEx[BLE_MIDI_SYSEX_MAX];
size_t incomingSysExLength = 0;
bool incomingSysExActive = false;

void reportBleFailure(const char *message) {
#if ARDUINO_USB_CDC_ON_BOOT
  Serial.println(message);
#else
  usbSerial.println(message);
#endif
}

bool appendSysExByte(uint8_t value) {
  if (incomingSysExLength >= sizeof(incomingSysEx)) {
    incomingSysExLength = 0;
    incomingSysExActive = false;
    return false;
  }
  incomingSysEx[incomingSysExLength++] = value;
  return true;
}

bool decodeSysExPacket(const BleMidiPacket &packet, uint8_t *output,
                       size_t capacity, size_t &outputLength) {
  outputLength = 0;
  if (packet.length < 2 || !(packet.data[0] & 0x80)) {
    return false;
  }

  size_t index = (packet.data[1] & 0x80) ? 2 : 1;
  bool previousByteWasTimestamp = true;
  while (index < packet.length) {
    const uint8_t value = packet.data[index++];
    if (!(value & 0x80)) {
      if (incomingSysExActive) {
        appendSysExByte(value);
      }
      previousByteWasTimestamp = false;
      continue;
    }

    previousByteWasTimestamp = !previousByteWasTimestamp;
    if (previousByteWasTimestamp) {
      continue;
    }

    if (value == 0xF0) {
      incomingSysExLength = 0;
      incomingSysExActive = true;
      appendSysExByte(value);
    } else if (value == 0xF7 && incomingSysExActive) {
      if (appendSysExByte(value) && incomingSysExLength <= capacity) {
        memcpy(output, incomingSysEx, incomingSysExLength);
        outputLength = incomingSysExLength;
        incomingSysExLength = 0;
        incomingSysExActive = false;
        return true;
      }
      incomingSysExLength = 0;
      incomingSysExActive = false;
    } else if (incomingSysExActive) {
      incomingSysExLength = 0;
      incomingSysExActive = false;
    }
  }
  return false;
}
}

bool startBleMidi() {
  if (!bleMidiRxQueue) {
    bleMidiRxQueue = xQueueCreate(BLE_MIDI_QUEUE_DEPTH, sizeof(BleMidiPacket));
    if (!bleMidiRxQueue) {
      reportBleFailure("BLE MIDI receive queue creation failed");
      return false;
    }
  }

  if (!BLE.begin(BLE_MIDI_NAME)) {
    reportBleFailure("BLE MIDI initialization failed");
    return false;
  }

  BLEServer server = BLE.createServer();
  if (!server) {
    reportBleFailure("BLE MIDI server creation failed");
    return false;
  }
  server.advertiseOnDisconnect(true);

  BLEService service = server.createService(BLEUUID(BLE_MIDI_SERVICE_UUID));
  if (!service) {
    reportBleFailure("BLE MIDI service creation failed");
    return false;
  }

  midiCharacteristic = service.createCharacteristic(
      BLEUUID(BLE_MIDI_CHARACTERISTIC_UUID),
      BLEProperty::Read | BLEProperty::WriteNR | BLEProperty::Notify,
      BLEPermission::ReadOpen | BLEPermission::WriteOpen);
  if (!midiCharacteristic) {
    reportBleFailure("BLE MIDI characteristic creation failed");
    return false;
  }

  midiCharacteristic.onWrite(
      [](BLECharacteristic &characteristic, const BLEConnInfo &) {
        size_t length = 0;
        const uint8_t *value = characteristic.getValue(&length);
        if (!bleMidiRxQueue || !value || length < 2 ||
            length > BLE_MIDI_PACKET_MAX) {
          return;
        }

        BleMidiPacket packet;
        packet.length = static_cast<uint8_t>(length);
        memcpy(packet.data, value, length);
        if (xQueueSend(bleMidiRxQueue, &packet, 0) != pdTRUE) {
          bleMidiRxOverflow.store(true, std::memory_order_relaxed);
        }
      });

  if (!server.start()) {
    reportBleFailure("BLE MIDI GATT server failed to start");
    return false;
  }

  BLEAdvertising advertising = server.getAdvertising();
  advertising.addServiceUUID(BLEUUID(BLE_MIDI_SERVICE_UUID));
  if (!advertising.start()) {
    reportBleFailure("BLE MIDI advertising failed to start");
    return false;
  }

  midiReady = true;
  return true;
}

bool bleMidiReady() {
  return midiReady;
}

bool bleMidiSubscribed() {
  return midiReady && midiCharacteristic.getSubscribedCount() > 0;
}

bool sendBleMidi(uint8_t status, uint8_t first, uint8_t second) {
  if (!bleMidiSubscribed()) return false;

  const uint16_t timestamp = millis() & 0x1FFF;
  uint8_t packet[] = {
      uint8_t(0x80 | ((timestamp >> 7) & 0x3F)),
      uint8_t(0x80 | (timestamp & 0x7F)),
      status,
      first,
      second};
  const uint8_t messageLength = (status & 0xF0) == 0xC0 || (status & 0xF0) == 0xD0 ? 2 : 3;
  return bool(midiCharacteristic.notify(packet, 2 + messageLength));
}

bool readBleMidiSysEx(uint8_t *data, size_t capacity, size_t &length) {
  length = 0;
  if (!data || !capacity || !bleMidiRxQueue) {
    return false;
  }

  if (bleMidiRxOverflow.exchange(false, std::memory_order_relaxed)) {
    reportBleFailure("BLE MIDI receive queue full; an incoming packet was dropped");
  }

  BleMidiPacket packet;
  while (xQueueReceive(bleMidiRxQueue, &packet, 0) == pdTRUE) {
    if (decodeSysExPacket(packet, data, capacity, length)) {
      return true;
    }
  }
  return false;
}

bool sendBleMidiSysEx(const uint8_t *data, size_t length) {
  if (!bleMidiSubscribed() || !data || length < 2 || data[0] != 0xF0 ||
      data[length - 1] != 0xF7) {
    return false;
  }

  const uint16_t timestamp = millis() & 0x1FFF;
  const uint8_t timestampHeader = 0x80 | ((timestamp >> 7) & 0x3F);
  const uint8_t timestampLow = 0x80 | (timestamp & 0x7F);
  size_t offset = 0;
  bool firstPacket = true;

  while (offset < length) {
    uint8_t packet[20];
    size_t packetLength = 0;
    packet[packetLength++] = timestampHeader;
    if (firstPacket) {
      packet[packetLength++] = timestampLow;
      packet[packetLength++] = data[offset++];
      firstPacket = false;
    }

    const size_t room = sizeof(packet) - packetLength;
    const size_t end = data[length - 1] == 0xF7 ? length - 1 : length;
    const size_t remaining = end - offset;
    if (data[length - 1] == 0xF7 && remaining + 2 <= room) {
      memcpy(packet + packetLength, data + offset, remaining);
      packetLength += remaining;
      packet[packetLength++] = timestampLow;
      packet[packetLength++] = 0xF7;
      offset = length;
    } else {
      const size_t chunk = remaining < room ? remaining : room;
      if (!chunk) {
        reportBleFailure("BLE MIDI could not packetize SysEx response");
        return false;
      }
      memcpy(packet + packetLength, data + offset, chunk);
      packetLength += chunk;
      offset += chunk;
    }

    if (!midiCharacteristic.notify(packet, packetLength)) {
      reportBleFailure("BLE MIDI SysEx notification failed");
      return false;
    }
    if (offset < length) {
      delay(2);
    }
  }
  return true;
}
