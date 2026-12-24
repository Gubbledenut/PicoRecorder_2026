#pragma once

#include <Arduino.h>

void startBleMidi();
bool bleMidiSubscribed();
uint32_t bleMidiGeneration();
bool sendBleMidi(uint8_t status, uint8_t first, uint8_t second);
bool readBleMidiSysEx(uint8_t *data, size_t capacity, size_t &length);
bool sendBleMidiSysEx(const uint8_t *data, size_t length);
void reportBleMidiErrors();
