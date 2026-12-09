#pragma once
#include <stdint.h>
#include <jarolift.h>
void shutterPositionCyclic();
void shutterPositionWebCommand(const char *payload);
void shutterPositionManual(ShutterMask mask, bool stopMotor = true);
void shutterPositionRemote(ShutterMask mask, JaroCmdType command = CMD_STOP);
void shutterPositionCommand(ShutterMask mask, JaroCmdType command);
void shutterPositionPublish();
void shutterPositionInvalidate(uint8_t channel);
bool shutterPositionBusy();

// Up to MAX_SHUTTERS waiting targets, one per shutter; independent moves overlap.
// Nearby timed stops of one remote share a group telegram. MQTT payload: 0..100.
bool shutterPositionReady(uint8_t channel);
bool shutterPositionTarget(uint8_t channel, const char *payload);
