// Original OpenPipe by Xulio Coira / OpenPipe Labs; see project README for credits.
#pragma once

#include <Arduino.h>

bool startBleMidi();
bool bleMidiReady();
bool bleMidiSubscribed();
bool sendBleMidi(uint8_t status, uint8_t first, uint8_t second);
bool readBleMidiSysEx(uint8_t *data, size_t capacity, size_t &length);
bool sendBleMidiSysEx(const uint8_t *data, size_t length);
