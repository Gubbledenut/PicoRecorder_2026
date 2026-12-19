// OpenPipe BLE MIDI transport for the Seeed nRF52 Arduino core.
#include "BleMidi.h"
#include "BleMidiCodec.h"

#include <bluefruit.h>
#include <atomic>
#include <string.h>

namespace {
const uint8_t SERVICE_UUID[] = {0x00, 0xC7, 0xC4, 0x4E, 0xE3, 0x6C, 0x51, 0xA7,
                                0x33, 0x4B, 0xE8, 0xED, 0x5A, 0x0E, 0xB8, 0x03};
const uint8_t CHARACTERISTIC_UUID[] = {0xF3, 0x6B, 0x10, 0x9D, 0x66, 0xF2, 0xA9, 0xA1,
                                       0x12, 0x41, 0x68, 0x38, 0xDB, 0xE5, 0x72, 0x77};
using BleMidiCodec::MAX_PACKET;
using BleMidiCodec::Packet;
constexpr size_t QUEUE_DEPTH = 32;

BLEService midiService(SERVICE_UUID);
BLECharacteristic midiCharacteristic(CHARACTERISTIC_UUID);
QueueHandle_t rxQueue = nullptr;
QueueHandle_t txQueue = nullptr;
std::atomic<uint32_t> generation{0};
std::atomic<bool> transportError{false};
bool ready = false;
BleMidiCodec::SysExDecoder decoder;
uint32_t decoderGeneration = 0;

void disconnected(uint16_t, uint8_t) {
  generation.fetch_add(1, std::memory_order_relaxed);
  if (rxQueue) xQueueReset(rxQueue);
}

void subscriptionChanged(uint16_t, BLECharacteristic *, uint16_t value) {
  if (!(value & BLE_GATT_HVX_NOTIFICATION)) {
    generation.fetch_add(1, std::memory_order_relaxed);
    if (rxQueue) xQueueReset(rxQueue);
  }
}

void receivePacket(uint16_t, BLECharacteristic *, uint8_t *data, uint16_t length) {
  if (!rxQueue || length < 2 || length > MAX_PACKET) {
    transportError.store(true, std::memory_order_relaxed);
    generation.fetch_add(1, std::memory_order_relaxed);
    return;
  }
  Packet packet{};
  packet.generation = generation.load(std::memory_order_relaxed);
  packet.length = length;
  memcpy(packet.bytes, data, length);
  if (xQueueSend(rxQueue, &packet, 0) != pdTRUE) {
    xQueueReset(rxQueue);
    generation.fetch_add(1, std::memory_order_relaxed);
    transportError.store(true, std::memory_order_relaxed);
  }
}

void transmitTask(void *) {
  Packet packet;
  for (;;) {
    if (xQueueReceive(txQueue, &packet, portMAX_DELAY) != pdTRUE) continue;
    while (packet.generation == generation.load(std::memory_order_relaxed) &&
           Bluefruit.connected() && midiCharacteristic.notifyEnabled()) {
      if (midiCharacteristic.notify(packet.bytes, packet.length)) break;
      transportError.store(true, std::memory_order_relaxed);
      vTaskDelay(pdMS_TO_TICKS(2));
    }
  }
}

bool enqueue(Packet *packets, size_t count) {
  if (!ready || !Bluefruit.connected() || !midiCharacteristic.notifyEnabled() ||
      uxQueueSpacesAvailable(txQueue) < count) return false;
  const uint32_t current = generation.load(std::memory_order_relaxed);
  for (size_t i = 0; i < count; ++i) {
    packets[i].generation = current;
    if (xQueueSend(txQueue, &packets[i], 0) != pdTRUE) {
      transportError.store(true, std::memory_order_relaxed);
      generation.fetch_add(1, std::memory_order_relaxed);
      return false;
    }
  }
  return true;
}

}

void startBleMidi() {
  rxQueue = xQueueCreate(QUEUE_DEPTH, sizeof(Packet));
  txQueue = xQueueCreate(QUEUE_DEPTH, sizeof(Packet));
  if (!rxQueue || !txQueue) {
    Serial.println("OpenPipe: BLE MIDI queue allocation failed");
    return;
  }
  Bluefruit.configPrphBandwidth(BANDWIDTH_MAX);
  if (!Bluefruit.begin()) {
    Serial.println("OpenPipe: Bluetooth initialization failed");
    return;
  }
  Bluefruit.setName("PicoRecorder nRF");
  Bluefruit.Periph.setDisconnectCallback(disconnected);
  Bluefruit.Periph.setConnInterval(9, 12);
  if (midiService.begin() != ERROR_NONE) {
    Serial.println("OpenPipe: BLE MIDI service initialization failed");
    return;
  }
  midiCharacteristic.setProperties(CHR_PROPS_READ | CHR_PROPS_WRITE |
                                   CHR_PROPS_WRITE_WO_RESP | CHR_PROPS_NOTIFY);
  midiCharacteristic.setPermission(SECMODE_OPEN, SECMODE_OPEN);
  midiCharacteristic.setMaxLen(MAX_PACKET);
  midiCharacteristic.setWriteCallback(receivePacket);
  midiCharacteristic.setCccdWriteCallback(subscriptionChanged);
  if (midiCharacteristic.begin() != ERROR_NONE ||
      xTaskCreate(transmitTask, "OP MIDI TX", 384, nullptr, 1, nullptr) != pdPASS) {
    Serial.println("OpenPipe: BLE MIDI characteristic or transmit task failed");
    return;
  }
  Bluefruit.Advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE);
  Bluefruit.Advertising.addService(midiService);
  Bluefruit.ScanResponse.addName();
  Bluefruit.Advertising.restartOnDisconnect(true);
  Bluefruit.Advertising.setInterval(32, 244);
  Bluefruit.Advertising.setFastTimeout(30);
  if (!Bluefruit.Advertising.start(0)) {
    Serial.println("OpenPipe: BLE advertising failed");
    return;
  }
  ready = true;
}

bool bleMidiSubscribed() {
  return ready && Bluefruit.connected() && midiCharacteristic.notifyEnabled();
}

uint32_t bleMidiGeneration() {
  return generation.load(std::memory_order_relaxed);
}

bool sendBleMidi(uint8_t status, uint8_t first, uint8_t second) {
  const uint16_t timestamp = millis() & 0x1FFF;
  Packet packet{};
  packet.length = ((status & 0xF0) == 0xC0 || (status & 0xF0) == 0xD0) ? 4 : 5;
  packet.bytes[0] = 0x80 | ((timestamp >> 7) & 0x3F);
  packet.bytes[1] = 0x80 | (timestamp & 0x7F);
  packet.bytes[2] = status;
  packet.bytes[3] = first;
  packet.bytes[4] = second;
  return enqueue(&packet, 1);
}

bool readBleMidiSysEx(uint8_t *data, size_t capacity, size_t &length) {
  length = 0;
  if (!data || !capacity || !rxQueue) return false;
  const uint32_t current = generation.load(std::memory_order_relaxed);
  if (current != decoderGeneration) {
    decoderGeneration = current;
    decoder.reset();
  }
  Packet packet;
  while (xQueueReceive(rxQueue, &packet, 0) == pdTRUE) {
    if (packet.generation == current && decoder.push(packet, data, capacity, length)) return true;
  }
  return false;
}

bool sendBleMidiSysEx(const uint8_t *data, size_t length) {
  Packet packets[5]{};
  const size_t count = BleMidiCodec::encodeSysEx(data, length, millis() & 0x1FFF, packets, 5);
  return count && enqueue(packets, count);
}

void reportBleMidiErrors() {
  if (transportError.exchange(false, std::memory_order_relaxed)) {
    Serial.println("OpenPipe: BLE MIDI transport error");
  }
}
