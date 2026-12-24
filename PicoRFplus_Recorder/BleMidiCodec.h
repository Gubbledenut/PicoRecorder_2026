#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace BleMidiCodec {
constexpr size_t MAX_PACKET = 64;
constexpr size_t ATT_PACKET = 20;

struct Packet {
  uint32_t generation;
  uint8_t length;
  uint8_t bytes[MAX_PACKET];
};

inline size_t encodeSysEx(const uint8_t *data, size_t length, uint16_t timestamp,
                          Packet *packets, size_t capacity) {
  if (!data || !packets || length < 2 || length > MAX_PACKET ||
      data[0] != 0xF0 || data[length - 1] != 0xF7) return 0;
  for (size_t i = 1; i < length - 1; ++i) {
    if (data[i] & 0x80) return 0;
  }
  const uint8_t header = 0x80 | ((timestamp >> 7) & 0x3F);
  const uint8_t low = 0x80 | (timestamp & 0x7F);
  size_t count = 0, offset = 0;
  while (offset < length) {
    if (count == capacity) return 0;
    Packet &packet = packets[count++];
    packet.length = 0;
    packet.bytes[packet.length++] = header;
    if (offset == 0) {
      packet.bytes[packet.length++] = low;
      packet.bytes[packet.length++] = data[offset++];
    }
    while (offset < length - 1 && packet.length < ATT_PACKET) {
      packet.bytes[packet.length++] = data[offset++];
    }
    if (offset == length - 1 && packet.length <= ATT_PACKET - 2) {
      packet.bytes[packet.length++] = low;
      packet.bytes[packet.length++] = data[offset++];
    }
  }
  return count;
}

class SysExDecoder {
 public:
  void reset() {
    length = 0;
    active = false;
  }

  bool push(const Packet &packet, uint8_t *output, size_t capacity, size_t &outputLength) {
    outputLength = 0;
    if (!output || packet.length < 2 || packet.length > MAX_PACKET ||
        !(packet.bytes[0] & 0x80)) return false;
    size_t index = (packet.bytes[1] & 0x80) ? 2 : 1;
    bool timestamp = true;
    while (index < packet.length) {
      const uint8_t byte = packet.bytes[index++];
      if (!(byte & 0x80)) {
        if (active) append(byte);
        timestamp = false;
        continue;
      }
      timestamp = !timestamp;
      if (timestamp) continue;
      if (byte == 0xF0) {
        length = 0;
        active = true;
        append(byte);
      } else if (byte == 0xF7 && active) {
        const bool complete = append(byte) && length <= capacity;
        if (complete) {
          memcpy(output, data, length);
          outputLength = length;
        }
        reset();
        return complete;
      } else if (active) {
        reset();
      }
    }
    return false;
  }

 private:
  bool append(uint8_t value) {
    if (length == sizeof(data)) {
      reset();
      return false;
    }
    data[length++] = value;
    return true;
  }
  uint8_t data[MAX_PACKET]{};
  size_t length = 0;
  bool active = false;
};
}
