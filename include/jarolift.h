#pragma once
#include <config.h>

void jaroCmdSetDevCnt(uint8_t remote, uint16_t value);
void jaroCmdReInit();
bool getCC1101State();
uint8_t getCC1101Rssi();
uint16_t jaroGetDevCnt(uint8_t remote);
// Enabled shutters of a mask, and their channel mask on one remote.
ShutterMask jaroEnabledShutters(ShutterMask mask);
uint16_t jaroRemoteChannels(ShutterMask mask, uint8_t remote);

void jaroliftSetup();
void jaroliftCyclic();

enum JaroCmdType { CMD_UP, CMD_DOWN, CMD_STOP, CMD_SET_SHADE, CMD_SHADE };
enum JaroCmdGrpType { CMD_GRP_UP, CMD_GRP_DOWN, CMD_GRP_STOP, CMD_GRP_SHADE };
enum JaroCmdSrvType { CMD_LEARN, CMD_UNLEARN, CMD_SET_END_POINT_UP, CMD_DEL_END_POINT_UP, CMD_SET_END_POINT_DOWN, CMD_DEL_END_POINT_DOWN };

struct JaroCommand {
  enum CommandType { SINGLE, GROUP, SERVICE } cmdType;
  union {
    struct {
      JaroCmdType type;
      uint8_t channel; // shutter index
    } single;
    struct {
      // One group telegram of one remote; jaroCmd() splits shutter masks.
      JaroCmdGrpType type;
      uint8_t remote;
      uint16_t channels;
      ShutterMask shutters;
    } group;
    struct {
      JaroCmdSrvType type;
      uint8_t channel; // shutter index
    } service;
  };
};

// Shutter commands use the shutter index; the shutter's remote and channel
// are taken from config.jaro. Group commands send one telegram per remote.
void jaroCmd(JaroCmdType type, uint8_t shutter);
void jaroCmd(JaroCmdGrpType type, ShutterMask mask);
void jaroCmd(JaroCmdSrvType type, uint8_t shutter);
// Immediate, loop-task-only sends for the timed position controller.
// A group send covering several remotes sends one telegram per remote.
bool jaroPositionSend(uint8_t shutter, JaroCmdType type);
bool jaroPositionGroupSend(ShutterMask mask, JaroCmdType type);
uint32_t jaroPositionSentAt();
bool jaroCommandsPending();

// Shared estimated opening: 0 closed, 100 open; -1 publishes MQTT None.
void mqttSendPosition(uint8_t shutter, int8_t position);
