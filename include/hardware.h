#pragma once
#include <stdint.h>

enum class OperatingState : uint8_t { Ready, Setup, Radio, Keys, SerialNumber, Network, Mqtt };
OperatingState operatingState();
bool boardPresetAvailable();
bool boardPresetMatches();
bool applyBoardPreset(const char *id);
void updateHardwareElements(const char *result = nullptr);
void statusLedSetup();
void statusLedCyclic();
