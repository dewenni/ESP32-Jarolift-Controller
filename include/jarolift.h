#pragma once

void jaroCmdSetDevCnt(uint16_t value);
void jaroCmdReInit();
bool getCC1101State();
bool jaroRadioReady(); // cached initialization result; no SPI query
uint8_t getCC1101Rssi();
uint16_t jaroGetDevCnt();

void jaroliftSetup();
void jaroliftCyclic();
void radioDiagnosticsCommand(uint32_t clientId, const char *value);

enum JaroCmdType { CMD_UP, CMD_DOWN, CMD_STOP, CMD_SET_SHADE, CMD_SHADE };
enum JaroCmdGrpType { CMD_GRP_UP, CMD_GRP_DOWN, CMD_GRP_STOP, CMD_GRP_SHADE };
enum JaroCmdSrvType { CMD_LEARN, CMD_UNLEARN, CMD_SET_END_POINT_UP, CMD_DEL_END_POINT_UP, CMD_SET_END_POINT_DOWN, CMD_DEL_END_POINT_DOWN };

struct JaroCommand {
  enum CommandType { SINGLE, GROUP, SERVICE } cmdType;
  union {
    struct {
      JaroCmdType type;
      uint8_t channel;
    } single;
    struct {
      JaroCmdGrpType type;
      uint16_t group_mask;
    } group;
    struct {
      JaroCmdSrvType type;
      uint8_t channel;
    } service;
  };
};

void jaroCmd(JaroCmdType type, uint8_t channel);
void jaroCmd(JaroCmdGrpType type, uint16_t group_mask);
void jaroCmd(JaroCmdSrvType type, uint8_t channel);
// Immediate, loop-task-only sends for the timed position controller.
bool jaroPositionSend(uint8_t channel, JaroCmdType type);
uint32_t jaroPositionSentAt();
bool jaroCommandsPending();

// Estimated opening: 0 closed, 100 open; -1 reports motion or MQTT None.
enum class ShutterMotion : uint8_t { Still, Opening, Closing };
void mqttSendPosition(uint8_t channel, int8_t position, ShutterMotion motion);
