#include <JaroliftController.h>
#include <basics.h>
#include <config.h>
#include <jarolift.h>
#include <mqtt.h>
#include <queue>
#include <timer.h>
#include <shutterPosition.h>
#include <remoteMapping.h>

#define MAX_CMD 40
#define SEND_CYCLE 500

static muTimer cmdTimer = muTimer();
static muTimer timerTimer = muTimer();
static const char *TAG = "JARO"; // LOG TAG

std::queue<JaroCommand> jaroCmdQueue;

JaroliftController jarolift;

/**
 * *******************************************************************
 * @brief   send expected position via mqtt
 * @param   channel, position
 * @return  none
 * *******************************************************************/
void mqttSendPosition(uint8_t shutter, int8_t position) {
  char topic[64];
  char pos[16];

  if(shutter>=MAX_SHUTTERS || position>100)return;
  if (mqttIsConnected()) {
    if(position<0) snprintf(pos,sizeof(pos),"None");
    else itoa(position, pos, 10);
    snprintf(topic, sizeof(topic), "%s%d", addTopic("/status/shutter/"), shutter + 1);
    mqttPublish(topic, pos, true);
  }
}

/**
 * *******************************************************************
 * @brief   send remote command via mqtt
 * @param   serial, function, rssi
 * @return  none
 * *******************************************************************/
void mqttSendRemote(uint32_t serial, int8_t function, uint16_t channel) {
  // Remote commands affect positioning even while MQTT is disabled/offline.
  const auto mapping=remoteMappingReceive(serial,channel,function);
  const ShutterMask affected=jaroEnabledShutters(mapping.targets);
  if (affected) {
    switch(function) {
    case 0x2: shutterPositionRemote(affected,CMD_DOWN); break;
    case 0x8: shutterPositionRemote(affected,CMD_UP); break;
    case 0x4: shutterPositionRemote(affected,CMD_STOP); break;
    case 0x3: shutterPositionRemote(affected,CMD_SHADE); break;
    default: break;
    }
  }

  char topic[64];
  char fun[8];
  char chBIN[18];
  int pos = 0;
  for (int i = 15; i >= 0; i--) {
    chBIN[pos++] = ((channel >> i) & 1) ? '1' : '0';
    if (i == 8) {
      chBIN[pos++] = ' ';
    }
  }
  chBIN[pos] = '\0';

  switch (function) {
  case 0x2:
    snprintf(fun, sizeof(fun), "DOWN");
    break;
  case 0x3:
    snprintf(fun, sizeof(fun), "SHADE");
    break;
  case 0x4:
    snprintf(fun, sizeof(fun), "STOP");
    break;
  case 0x8:
    snprintf(fun, sizeof(fun), "UP");
    break;
  default:
    snprintf(fun, sizeof(fun), "0x%x", function);
    break;
  }

  const char *remoteName=mapping.name?mapping.name:"unknown";

  JsonDocument remoteJSON;
  remoteJSON["name"] = remoteName;
  remoteJSON["cmd"] = fun;
  remoteJSON["chBin"] = chBIN;
  remoteJSON["chDec"] = channel;

  char sendremoteJSON[255];
  serializeJson(remoteJSON, sendremoteJSON);
  snprintf(topic, sizeof(topic), "%s%08lx", addTopic("/status/remote/"), serial);

  if(mqttIsConnected()) mqttPublish(topic, sendremoteJSON, false);

  ESP_LOGI(TAG, "received remote signal | serial: 0x%08lx | cmd: %s, | channel: %s", serial, fun, chBIN);
}

/**
 * *******************************************************************
 * @brief   enabled shutters of a mask
 * @param   mask
 * @return  mask without disabled shutters
 * *******************************************************************/
ShutterMask jaroEnabledShutters(ShutterMask mask) {
  for (uint8_t s = 0; s < MAX_SHUTTERS; ++s)
    if (!config.jaro.ch_enable[s] || config.jaro.ch_remote[s] >= MAX_REMOTES || config.jaro.ch_channel[s] >= REMOTE_CHANNELS)
      mask &= ~shutterBit(s);
  return mask;
}

/**
 * *******************************************************************
 * @brief   channel mask of one remote for the enabled shutters of a mask
 * @param   mask, remote
 * @return  channel bit mask of the remote
 * *******************************************************************/
uint16_t jaroRemoteChannels(ShutterMask mask, uint8_t remote) {
  uint16_t channels = 0;
  mask = jaroEnabledShutters(mask);
  for (uint8_t s = 0; s < MAX_SHUTTERS; ++s)
    if ((mask & shutterBit(s)) && config.jaro.ch_remote[s] == remote)
      channels |= uint16_t(1) << config.jaro.ch_channel[s];
  return channels;
}

// Select the shutter's remote; returns its channel or 0xFF if unusable.
static uint8_t selectShutter(uint8_t shutter) {
  if (shutter >= MAX_SHUTTERS || !jaroEnabledShutters(shutterBit(shutter))) return 0xFF;
  const uint8_t remote = config.jaro.ch_remote[shutter];
  jarolift.selectRemote(remote, config.jaro.remote[remote].serial);
  return config.jaro.ch_channel[shutter];
}

// Shutters of one remote within a mask.
static ShutterMask remoteShutters(ShutterMask mask, uint8_t remote) {
  mask = jaroEnabledShutters(mask);
  for (uint8_t s = 0; s < MAX_SHUTTERS; ++s)
    if (config.jaro.ch_remote[s] != remote) mask &= ~shutterBit(s);
  return mask;
}

/**
 * *******************************************************************
 * @brief   add jarolift command to buffer
 * @param   type, shutter
 * @return  none
 * *******************************************************************/
// The radio is not initialized in setup mode, so commands are not queued.
static bool radioOff() {
  if (setupMode) ESP_LOGW(TAG, "setup mode: radio is off, command ignored");
  return setupMode;
}

void jaroCmd(JaroCmdType type, uint8_t channel) {
  if (radioOff() || channel >= MAX_SHUTTERS || !jaroEnabledShutters(shutterBit(channel))) return;
  if (shutterPositionBusy()) shutterPositionManual(shutterBit(channel));
  if (jaroCmdQueue.size() < MAX_CMD) {
    jaroCmdQueue.push({JaroCommand::SINGLE, {.single = {type, channel}}});
    ESP_LOGD(TAG, "add single cmd to buffer: %i, %i", type, channel + 1);
  } else {
    ESP_LOGE(TAG, "too many commands within too short time");
  }
}

void jaroCmd(JaroCmdGrpType type, ShutterMask mask) {
  mask = jaroEnabledShutters(mask);
  if (!mask || radioOff()) return;
  if (shutterPositionBusy()) shutterPositionManual(mask);
  // One group telegram per remote; the receivers check the remote's serial.
  for (uint8_t remote = 0; remote < MAX_REMOTES; ++remote) {
    const ShutterMask shutters = remoteShutters(mask, remote);
    if (!shutters) continue;
    if (jaroCmdQueue.size() >= MAX_CMD) {
      ESP_LOGE(TAG, "too many commands within too short time");
      return;
    }
    JaroCommand cmd{JaroCommand::GROUP};
    cmd.group = {type, remote, jaroRemoteChannels(shutters, remote), shutters};
    jaroCmdQueue.push(cmd);
    ESP_LOGD(TAG, "add group cmd to buffer: %i, remote %i, %04X", type, remote + 1, cmd.group.channels);
  }
}

void jaroCmd(JaroCmdSrvType type, uint8_t channel) {
  if (radioOff() || channel >= MAX_SHUTTERS || !jaroEnabledShutters(shutterBit(channel))) return;
  if (shutterPositionBusy()) shutterPositionManual(shutterBit(channel));
  if (jaroCmdQueue.size() < MAX_CMD) {
    jaroCmdQueue.push({JaroCommand::SERVICE, {.service = {type, channel}}});
    ESP_LOGD(TAG, "add service cmd to buffer: %i, %i", type, channel + 1);
  } else {
    ESP_LOGE(TAG, "too many commands within too short time");
  }
}

/**
 * *******************************************************************
 * @brief   Jarolift Setup function
 * @param   none
 * @return  none
 * *******************************************************************/
void jaroliftSetup() {

  // initialize
  ESP_LOGI(TAG, "initializing the CC1101 Transceiver");
  jarolift.setGPIO(config.gpio.sck, config.gpio.miso, config.gpio.mosi, config.gpio.cs, config.gpio.gdo0, config.gpio.gdo2);
  jarolift.setKeys(config.jaro.masterMSB, config.jaro.masterLSB);
  jarolift.selectRemote(0, config.jaro.remote[0].serial);
  jarolift.setLegacyLearnMode(!config.jaro.learn_mode);
  jarolift.begin();

  if (jarolift.getCC1101State()) {
    ESP_LOGI(TAG, "CC1101 Transceiver connected!");
  } else {
    ESP_LOGE(TAG, "CC1101 Transceiver NOT connected!");
  }

  ESP_LOGI(TAG, "read Device Counter of remote 1 from FLASH: %i", jarolift.getDeviceCounter(0));

  jarolift.setRemoteCallback(mqttSendRemote);
}

void jaroCmdReInit() { shutterPositionManual(ALL_SHUTTERS); jaroliftSetup(); };
void jaroCmdSetDevCnt(uint8_t remote, uint16_t value) { if (remote < MAX_REMOTES) jarolift.setDeviceCounter(remote, value); };
uint16_t jaroGetDevCnt(uint8_t remote) { return remote < MAX_REMOTES ? jarolift.getDeviceCounter(remote) : 0; };
bool getCC1101State() { return jarolift.getCC1101State(); };
uint8_t getCC1101Rssi() { return jarolift.getRssi(); }

/**
 * *******************************************************************
 * @brief   execute jarolift commands from buffer
 * @param   type, channel
 * @return  none
 * *******************************************************************/
void processJaroCommands() {
  if (!jaroCmdQueue.empty()) {
    JaroCommand cmd = jaroCmdQueue.front();
    uint8_t channel = 0;
    ShutterMask mask = 0;
    if (cmd.cmdType == JaroCommand::GROUP) {
      // The configuration may have changed while the command was queued.
      if (cmd.group.remote >= MAX_REMOTES || !cmd.group.channels) {jaroCmdQueue.pop(); return;}
      jarolift.selectRemote(cmd.group.remote, config.jaro.remote[cmd.group.remote].serial);
      mask = cmd.group.shutters;
    } else {
      const uint8_t shutter = cmd.cmdType == JaroCommand::SERVICE ? cmd.service.channel : cmd.single.channel;
      channel = selectShutter(shutter);
      if (channel == 0xFF) {jaroCmdQueue.pop(); return;}
      mask = shutterBit(shutter);
    }
    shutterPositionManual(mask);
    if (cmd.cmdType == JaroCommand::SERVICE) shutterPositionInvalidate(cmd.service.channel);

    if (cmd.cmdType == JaroCommand::SINGLE) {
      // Indexed by JaroCmdType.
      static const JaroliftController::commands singleCmd[] = {JaroliftController::CMD_UP, JaroliftController::CMD_DOWN,
                                                               JaroliftController::CMD_STOP, JaroliftController::CMD_SET_SHADE,
                                                               JaroliftController::CMD_SHADE};
      static const char *singleName[] = {"UP", "DOWN", "STOP", "SETSHADE", "SHADE"};
      const uint8_t shutter = cmd.single.channel;
      const uint8_t remote = config.jaro.ch_remote[shutter];
      const uint16_t counter = jarolift.getDeviceCounter(remote);
      jarolift.cmdChannel(singleCmd[cmd.single.type], channel);
      ESP_LOGI(TAG, "execute cmd: %s - shutter %u (%s) - remote %u serial %06lx channel %u - counter %u - %s",
               singleName[cmd.single.type], shutter + 1, config.jaro.ch_name[shutter], remote + 1,
               (unsigned long)config.jaro.remote[remote].serial, channel + 1, counter, jarolift.lastTxOK() ? "sent" : "TX failed");
      if(jarolift.lastTxOK()) shutterPositionCommand(mask,cmd.single.type);
    } else if (cmd.cmdType == JaroCommand::GROUP) {
      static const JaroliftController::commands groupCmd[] = {JaroliftController::CMD_UP, JaroliftController::CMD_DOWN,
                                                              JaroliftController::CMD_STOP, JaroliftController::CMD_SHADE};
      static const char *groupName[] = {"UP", "DOWN", "STOP", "SHADE"};
      const uint16_t counter = jarolift.getDeviceCounter(cmd.group.remote);
      jarolift.cmdGroup(groupCmd[cmd.group.type], cmd.group.channels);
      ESP_LOGI(TAG, "execute group cmd: %s - remote %i serial %06lx - channel mask %04X - counter %u - %s", groupName[cmd.group.type],
               cmd.group.remote + 1, (unsigned long)config.jaro.remote[cmd.group.remote].serial, cmd.group.channels, counter,
               jarolift.lastTxOK() ? "sent" : "TX failed");
      if(jarolift.lastTxOK()) {
        const JaroCmdType type=cmd.group.type==CMD_GRP_UP?CMD_UP:cmd.group.type==CMD_GRP_DOWN?CMD_DOWN:cmd.group.type==CMD_GRP_STOP?CMD_STOP:CMD_SHADE;
        shutterPositionCommand(mask,type);
      }
    } else if (cmd.cmdType == JaroCommand::SERVICE) {
      switch (cmd.service.type) {
      case CMD_LEARN:
        jarolift.cmdLearn(cmd.service.channel);
        ESP_LOGI(TAG, "execute service cmd: CMD_LEARN - channel: %i", cmd.single.channel + 1);
        break;
      case CMD_UNLEARN:
        jarolift.cmdUnlearn(cmd.service.channel);
        ESP_LOGI(TAG, "execute service cmd: CMD_UNLEARN - channel: %i", cmd.single.channel + 1);
        break;
      case CMD_SET_END_POINT_UP:
        jarolift.cmdSetEndPointUp(cmd.service.channel);
        ESP_LOGI(TAG, "execute service cmd: SET_END_POINT_UP - channel: %i", cmd.single.channel + 1);
        break;
      case CMD_DEL_END_POINT_UP:
        jarolift.cmdDeleteEndPointUp(cmd.service.channel);
        ESP_LOGI(TAG, "execute service cmd: CMD_DEL_END_POINT_UP - channel: %i", cmd.single.channel + 1);
        break;
      case CMD_SET_END_POINT_DOWN:
        jarolift.cmdSetEndPointDown(cmd.service.channel);
        ESP_LOGI(TAG, "execute service cmd: SET_END_POINT_DOWN - channel: %i", cmd.single.channel + 1);
        break;
      case CMD_DEL_END_POINT_DOWN:
        jarolift.cmdDeleteEndPointDown(cmd.service.channel);
        ESP_LOGI(TAG, "execute service cmd: CMD_DEL_END_POINT_DOWN - channel: %i", cmd.single.channel + 1);
        break;
      }
    }

    jaroCmdQueue.pop();
  }
}

/**
 * *******************************************************************
 * @brief   jarolift cyclic function
 * @param   none
 * @return  none
 * *******************************************************************/
void jaroliftCyclic() {
  remoteMappingCyclic();
  shutterPositionCyclic();

  if (cmdTimer.cycleTrigger(SEND_CYCLE)) {
    processJaroCommands();
  }

  if (timerTimer.cycleTrigger(10000)) {
    timerCyclic();
  }

  jarolift.loop();
}
bool jaroCommandsPending() { return !jaroCmdQueue.empty(); }
uint32_t jaroPositionSentAt() { return jarolift.lastTxMs(); }
bool jaroPositionSend(uint8_t shutter, JaroCmdType type) {
  if (!jarolift.ready()) return false;
  const uint8_t channel = selectShutter(shutter);
  if (channel == 0xFF) return false;
  switch(type) {
  case CMD_UP: jarolift.cmdChannel(JaroliftController::CMD_UP, channel); break;
  case CMD_DOWN: jarolift.cmdChannel(JaroliftController::CMD_DOWN, channel); break;
  case CMD_STOP: jarolift.cmdChannel(JaroliftController::CMD_STOP, channel); break;
  default: return false;
  }
  return jarolift.lastTxOK();
}
bool jaroPositionGroupSend(ShutterMask mask, JaroCmdType type) {
  mask = jaroEnabledShutters(mask);
  if (!mask || !jarolift.ready()) return false;
  JaroliftController::commands command;
  switch(type) {
  case CMD_UP: command = JaroliftController::CMD_UP; break;
  case CMD_DOWN: command = JaroliftController::CMD_DOWN; break;
  case CMD_STOP: command = JaroliftController::CMD_STOP; break;
  default: return false;
  }
  for (uint8_t remote = 0; remote < MAX_REMOTES; ++remote) {
    const uint16_t channels = jaroRemoteChannels(mask, remote);
    if (!channels) continue;
    jarolift.selectRemote(remote, config.jaro.remote[remote].serial);
    jarolift.cmdGroup(command, channels);
    if (!jarolift.lastTxOK()) return false;
  }
  return true;
}
