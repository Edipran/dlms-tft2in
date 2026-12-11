#pragma once
#include <Arduino.h>
void presetBegin();
bool presetSave(uint8_t slot);
bool presetLoad(uint8_t slot);
bool presetGetName(uint8_t slot, char *name, size_t nameSize);
bool presetSetName(uint8_t slot, const char *name);
