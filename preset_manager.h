#pragma once
#include <Arduino.h>
void presetBegin();
bool presetSave(uint8_t slot);
bool presetLoad(uint8_t slot);
