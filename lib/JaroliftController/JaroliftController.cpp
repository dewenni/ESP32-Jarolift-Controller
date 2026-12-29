// JaroliftController.cpp
#include "JaroliftController.h"
#include "esp32-hal-periman.h"

// Definition of the static instance pointer
JaroliftController *JaroliftController::instance_ = nullptr;

JaroliftController::JaroliftController()
    : devCount_(0), deviceKeyMSB_(0), deviceKeyLSB_(0), button_(0), discL_(0), discH_(0), disc_(0), newSerial_(0), encrypted_(0), pack_(0),
      pbWrite_(0), rxSerial_(0), rxHopCode_(0), rxFunction_(0), rxDiscH_(0), initOK_(false), steadyCount_(0), rxDataReady_(false) {

  memset((void *)lowBuf_, 0, sizeof(lowBuf_));
  memset((void *)hiBuf_, 0, sizeof(hiBuf_));

  uint8_t defaultDiscLow[16] = {0x1, 0x2, 0x4, 0x8, 0x10, 0x20, 0x40, 0x80, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0};
  uint8_t defaultDiscHigh[16] = {0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x1, 0x2, 0x4, 0x8, 0x10, 0x20, 0x40, 0x80};
  memcpy(discLowArr_, defaultDiscLow, sizeof(discLowArr_));
  memcpy(discHighArr_, defaultDiscHigh, sizeof(discHighArr_));

  config_.serial = 0;
  config_.learnMode = true;
  config_.masterMSB = 0;
  config_.masterLSB = 0;

  // Set the Singleton instance
  instance_ = this;
}

JaroliftController::~JaroliftController() { instance_ = nullptr; }

//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
// helper and setter functions
//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++

/**
 *******************************************************************
 * @brief   set gpio for CC1101
 * @param   sck, miso, mosi, cs, gd0, gd2
 * @return  none
 * *******************************************************************/
void JaroliftController::setGPIO(int sck, int miso, int mosi, int cs, int gdo0, int gdo2) {
  gpio_.sck = sck;
  gpio_.miso = miso;
  gpio_.mosi = mosi;
  gpio_.cs = cs;
  gpio_.gdo0 = gdo0;
  gpio_.gdo2 = gdo2;
}

/**
 *******************************************************************
 * @brief   set the 24-bit base serial number (six hex digits)
 * @param   serial
 * @return  none
 * *******************************************************************/
void JaroliftController::setBaseSerial(uint32_t serial) {
  if (serial > 0x00FFFFFFUL)
    ESP_LOGW(TAG, "[KQ-TX] base serial %08lx exceeds 24 bits", (unsigned long)serial);
  config_.serial = serial & 0x00FFFFFFUL;
  ESP_LOGI(TAG, "Set base serial: 0x%06lx", (unsigned long)config_.serial);
}

/**
 *******************************************************************
 * @brief   combine the 24-bit base serial with the 4-bit channel index
 * @param   channel index, 0 to 15
 * @return  28-bit serial number, or UINT32_MAX for an invalid channel
 * *******************************************************************/
uint32_t JaroliftController::getSerial(uint8_t channel) {
  if (channel >= 16) {
    ESP_LOGE(TAG, "[KQ-TX] invalid channel=%lu", (unsigned long)channel);
    return UINT32_MAX;
  }
  const uint32_t serial = (config_.serial << 4) | channel;
  ESP_LOGD(TAG, "serial: 0x%07lx | channel: %lu", (unsigned long)serial, (unsigned long)(channel + 1));
  return serial;
}

bool JaroliftController::setChannelSerial(uint8_t channel) {
  const uint32_t serial = getSerial(channel);
  if (serial == UINT32_MAX) {
    lastTxOK_ = false;
    return false;
  }
  newSerial_ = serial;
  return true;
}

/**
 *******************************************************************
 * @brief   set legacy learn mode
 * @param   legacyMode
 * @return  none
 * *******************************************************************/
void JaroliftController::setLegacyLearnMode(bool legacyMode) { config_.learnMode = !legacyMode; }

/**
 *******************************************************************
 * @brief   set jarolift master keys
 * @param   masterMSB, masterLSB
 * @return  none
 * *******************************************************************/
void JaroliftController::setKeys(unsigned long masterMSB, unsigned long masterLSB) {
  config_.masterMSB = masterMSB;
  config_.masterLSB = masterLSB;
}

/**
 *******************************************************************
 * @brief   get state if CC1101 is connected
 * @param   none
 * @return  none
 * *******************************************************************/
bool JaroliftController::getCC1101State() { return cc1101_.connected(); }

/**
 *******************************************************************
 * @brief   get state if CC1101 is connected
 * @param   none
 * @return  none
 * *******************************************************************/
uint16_t JaroliftController::getDeviceCounter() {
  nvs_handle_t nvsHandle;
  esp_err_t err = nvs_open("device_data", NVS_READWRITE, &nvsHandle);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Failed to open NVS");
    return 0;
  }
  uint16_t counter = 0;
  err = nvs_get_u16(nvsHandle, "devcnt", &counter);
  if (err == ESP_ERR_NVS_NOT_FOUND) {
    // try to read from EEPROM if not found in NVS (migration)
    EEPROM.get(0, counter);
    nvs_set_u16(nvsHandle, "devcnt", counter);
    nvs_commit(nvsHandle);
    ESP_LOGI(TAG, "Migrated devcnt=%d from EEPROM to NVS", counter);
  }
  nvs_close(nvsHandle);
  if (counter == 0) {
    counter = 1;
    setDeviceCounter(counter);
  }
  return counter;
}

/**
 *******************************************************************
 * @brief   set device counter
 * @param   newDevCnt
 * @return  none
 * *******************************************************************/
void JaroliftController::setDeviceCounter(uint16_t newDevCnt) {
  devCount_ = newDevCnt;
  nvs_handle_t nvsHandle;
  esp_err_t err = nvs_open("device_data", NVS_READWRITE, &nvsHandle);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Failed to open NVS");
    return;
  }
  nvs_set_u16(nvsHandle, "devcnt", devCount_);
  nvs_commit(nvsHandle);
  nvs_close(nvsHandle);
  delay(100);
}

/**
 *******************************************************************
 * @brief   update and increment device counter
 * @param   increment
 * @return  none
 * *******************************************************************/
void JaroliftController::updateDeviceCounter(bool increment) {
  devCount_ = getDeviceCounter();
  if (increment) {
    devCount_++;
    setDeviceCounter(devCount_);
  }
}

//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
// CC1101 radio functions group
//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++

/**
 *******************************************************************
 * @brief   Attach the RMT transmitter to GDO0
 * @param   none
 * @return  none
 * *******************************************************************/
void JaroliftController::initRmt() {
  rmtOK_ = rmtInit(gpio_.gdo0, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_2, kRmtResolutionHz);
  if (rmtOK_) {
    rmtSetEOT(gpio_.gdo0, HIGH); // idle level after each telegram = carrier off
    rmt_data_t idle = {1, HIGH, 1, HIGH};
    rmtWrite(gpio_.gdo0, &idle, 1, RMT_WAIT_FOR_EVER); // set line to idle level
    ESP_LOGI(TAG, "RMT TX ready on GDO0 (GPIO %d)", gpio_.gdo0);
  } else {
    ESP_LOGE(TAG, "RMT init on GDO0 (GPIO %d) failed", gpio_.gdo0);
  }
}

/**
 *******************************************************************
 * @brief   append one level segment to the RMT symbol buffer
 * @details the CC1101 is in asynchronous TX mode: GDO0 LOW = carrier on
 *          (PATABLE[0]), GDO0 HIGH = carrier off (PATABLE[1])
 * @param   level, durationUs
 * @return  none
 * *******************************************************************/
void JaroliftController::txAddLevel(uint8_t level, uint16_t durationUs) {
  if (txSymbolCount_ >= kMaxTxSymbols) {
    ESP_LOGE(TAG, "RMT symbol buffer overflow");
    return;
  }
  rmt_data_t &sym = txSymbols_[txSymbolCount_];
  if (!txHalfUsed_) {
    sym.level0 = level;
    sym.duration0 = durationUs;
    sym.level1 = level; // placeholder, completed by the next segment
    sym.duration1 = 0;
    txHalfUsed_ = true;
  } else {
    sym.level1 = level;
    sym.duration1 = durationUs;
    txHalfUsed_ = false;
    txSymbolCount_++;
  }
}

/**
 *******************************************************************
 * @brief   Generates sync-pulses (protocoll start)
 * @param   length
 * @return  none
 * *******************************************************************/
void JaroliftController::radioTxFrame(int length) {
  for (int i = 0; i < length; ++i) {
    txAddLevel(LOW, 400);
    txAddLevel(HIGH, 380);
  }
}

/**
 *******************************************************************
 * @brief   Sending of high_group_bits 8-16 (discH_)
 * @param   none
 * @return  none
 * *******************************************************************/
void JaroliftController::radioTxGroupH() {
  for (int i = 0; i < 8; i++) {
    int bitVal = (discH_ >> i) & 0x1;
    if (bitVal == 1) {
      txAddLevel(LOW, kLowPulse);
      txAddLevel(HIGH, kHighPulse);
    } else {
      txAddLevel(LOW, kHighPulse);
      txAddLevel(HIGH, kLowPulse);
    }
  }
}

/**
 *******************************************************************
 * @brief   tx routine to send data
 * @details The complete telegram is built as RMT symbols and output by
 *          the RMT peripheral. The pulse timing is therefore exact even
 *          on single core chips (ESP32-S2) where WiFi interrupts used to
 *          stretch the software delays and corrupt the telegram.
 *          If the CC1101 did not transmit, it is set up again and the same
 *          telegram is sent once more. Motors ignore a repeated counter.
 * @param   repetitions
 * @return  whether the telegram was transmitted
 * *******************************************************************/
bool JaroliftController::radioTx(int repetitions) {
  pack_ = ((button_ & 0xFULL) << 60) | ((newSerial_ & 0x0FFFFFFFULL) << 32) | encrypted_;

  // build telegram once
  txSymbolCount_ = 0;
  txHalfUsed_ = false;
  txAddLevel(LOW, 1150);
  radioTxFrame(13);
  txAddLevel(HIGH, 3500);
  for (int i = 0; i < 64; i++) {
    int bitVal = (pack_ >> i) & 0x1;
    if (bitVal == 1) {
      txAddLevel(LOW, kLowPulse);
      txAddLevel(HIGH, kHighPulse);
    } else {
      txAddLevel(LOW, kHighPulse);
      txAddLevel(HIGH, kLowPulse);
    }
  }
  radioTxGroupH();
  if (txHalfUsed_) { // odd number of segments: close last symbol with idle level
    txAddLevel(HIGH, 1);
  }

  lastTxOK_ = radioSend(repetitions);
  if (!lastTxOK_) {
    ESP_LOGW(TAG, "CC1101 did not transmit - re-init and resend");
    if (initRadio()) {
      enterTx();
      lastTxOK_ = radioSend(repetitions);
    }
    if (lastTxOK_)
      radioRecoveries_++;
    else
      ESP_LOGE(TAG, "CC1101 did not transmit - telegram lost");
  }
  return lastTxOK_;
}

/**
 *******************************************************************
 * @brief   output the prepared telegram
 * @param   repetitions
 * @return  whether it was sent with the CC1101 in TX state
 * *******************************************************************/
bool JaroliftController::radioSend(int repetitions) {
  if (perimanGetPinBusType(gpio_.gdo0) != ESP32_BUS_TYPE_RMT_TX) {
    ESP_LOGW(TAG, "GDO0 (GPIO %d) is no longer attached to RMT (bus type %d) - re-init", gpio_.gdo0, (int)perimanGetPinBusType(gpio_.gdo0));
    initRmt();
  }
  if (!rmtOK_) {
    ESP_LOGE(TAG, "RMT not initialized - telegram not sent");
    return false;
  }

  int okCount = 0;
  for (int a = 0; a < repetitions; a++) {
    if (rmtWrite(gpio_.gdo0, txSymbols_, txSymbolCount_, RMT_WAIT_FOR_EVER)) {
      if (okCount == 0) lastTxMs_ = millis();
      okCount++;
    } else {
      ESP_LOGE(TAG, "rmtWrite failed");
    }
    delay(16); // pause between repetitions, line stays HIGH (carrier off)
  }
  // The CC1101 stays in TX until enterRx(), any other state means no carrier.
  const uint8_t marcState = cc1101_.readStatusReg(CC1101_MARCSTATE) & 0x1F;
  ESP_LOGD(TAG, "TX via RMT: %u symbols, %d/%d repetitions sent, MARCSTATE 0x%02X", (unsigned)txSymbolCount_, okCount, repetitions, marcState);
  // A transmitted repetition may already have advanced the receiver counter.
  return okCount > 0 && marcState == 0x13;
}

/**
 *******************************************************************
 * @brief   put CC1101 to receive mode
 * @param   none
 * @return  none
 * *******************************************************************/
void JaroliftController::enterRx() {
  cc1101_.setRxState();
  delay(2);
  unsigned long startTime = micros();
  uint8_t marcState = 0;
  while (((marcState = cc1101_.readStatusReg(CC1101_MARCSTATE)) & 0x1F) != 0x0D) {
    if (micros() - startTime > 50000)
      break;
  }
}

/**
 *******************************************************************
 * @brief   put CC1101 to send mode
 * @param   none
 * @return  none
 * *******************************************************************/
void JaroliftController::enterTx() {
  cc1101_.setTxState();
  delay(2);
  unsigned long startTime = micros();
  uint8_t marcState = 0;
  while (((marcState = cc1101_.readStatusReg(CC1101_MARCSTATE)) & 0x1F) != 0x13 && ((marcState & 0x1F) != 0x14) && ((marcState & 0x1F) != 0x15)) {
    if (micros() - startTime > 50000)
      break;
  }
}

/**
 *******************************************************************
 * @brief   calculate RSSI value (Received Signal Strength Indicator)
 * @param   none
 * @return  none
 * *******************************************************************/
uint8_t JaroliftController::getRssi() {
  uint8_t rssi = cc1101_.readReg(CC1101_RSSI, CC1101_STATUS_REGISTER);
  uint8_t value = 0;
  if (rssi >= 128) {
    value = 255 - rssi;
    value = value / 2;
    value = value + 74;
  } else {
    value = rssi / 2;
    value = value + 74;
  }
  return value;
}

/**
 *******************************************************************
 * @brief   Calculate device keys based on serial and master keys
 * @param   none
 * @return  none
 * *******************************************************************/
void JaroliftController::generateKey() {
  Keeloq k(config_.masterMSB, config_.masterLSB);
  uint64_t keyInput = newSerial_ | 0x20000000;
  unsigned long enc = k.decrypt(keyInput);
  deviceKeyLSB_ = enc;
  keyInput = newSerial_ | 0x60000000;
  enc = k.decrypt(keyInput);
  deviceKeyMSB_ = enc;
}

/**
 *******************************************************************
 * @brief   Generation of the encrypted message (Hopcode)
 * @param   none
 * @return  none
 * *******************************************************************/
void JaroliftController::generateEncrypted() {
  Keeloq k(deviceKeyMSB_, deviceKeyLSB_);
  devCount_ = getDeviceCounter();
  unsigned int result = (disc_ << 16) | devCount_; // Append counter value to discrimination value
  encrypted_ = k.encrypt(result);
}

/**
 *******************************************************************
 * @brief   encrypt device keys from received hopcode based on received Serialnumber
 * @details Here normal key-generation is used according to 00745a_c.PDF Appendix G.
 * @details https://github.com/hnhkj/documents/blob/master/KEELOQ/docs/AN745/00745a_c.pdf
 * @param   none
 * @return  none
 * *******************************************************************/
void JaroliftController::rxKeyGen() {
  Keeloq k(config_.masterMSB, config_.masterLSB);
  uint32_t keylow = rxSerial_ | 0x20000000;
  unsigned long enc = k.decrypt(keylow);
  deviceKeyLSB_ = enc; // Stores LSB devicekey 16Bit
  keylow = rxSerial_ | 0x60000000;
  enc = k.decrypt(keylow);
  deviceKeyMSB_ = enc; // Stores MSB devicekey 16Bit
}

/**
 *******************************************************************
 * @brief   encrypt received hopcode based calculated device keys
 * @param   none
 * @return  none
 * *******************************************************************/
uint32_t JaroliftController::rxDecode() {
  Keeloq k(deviceKeyMSB_, deviceKeyLSB_);
  unsigned int result = rxHopCode_;
  return k.decrypt(result);
}

/**
 *******************************************************************
 * @brief   Interrupt-Service-Routine (ISR)
 * @param   none
 * @return  none
 * *******************************************************************/
void IRAM_ATTR JaroliftController::radioRxMeasureISR() {
  if (instance_) {
    instance_->handleRadioRxMeasure();
  }
}

/**
 *******************************************************************
 * @brief   Handling incoming data
 * @param   none
 * @return  none
 * *******************************************************************/
// Both ISR and loop use the same lock. A ready frame is immutable until
// loop has decoded it; no logging, SPI, allocation or callbacks run in the ISR.
void IRAM_ATTR JaroliftController::handleRadioRxMeasure() {
  portENTER_CRITICAL_ISR(&rxMux_);
  measureRxEdge();
  portEXIT_CRITICAL_ISR(&rxMux_);
}

void IRAM_ATTR JaroliftController::finishRxFrame() {
  rxUndo_.riseStored = rxUndo_.fallStored = false;
  if (rxCapturing_ && pbWrite_ >= 65 && pbWrite_ <= 75) {
    rxDataReady_ = true;
  } else {
    pbWrite_ = 0;
    rxCapturing_ = false;
  }
}

void IRAM_ATTR JaroliftController::measureRxEdge() {
  if (rxDataReady_)
    return;
  const unsigned long now = micros();
  const int state = digitalRead(gpio_.gdo2);
  if (rxCapturing_ && now - rxLastPulse_ > 3500) {
    finishRxFrame();
    if (rxDataReady_)
      return;
  }
  // Adapted from Reinhard-M's RX glitch filter in Banabas PRs #20/#21.
  // Undo both edges of a spike, preserving the full surrounding pulse.
  if (state) {
    const unsigned long width = now - lineDown_;
    if (width < kDebounce) {
      lineDown_ = rxUndo_.lineDown;
      if (rxUndo_.fallStored)
        hiBuf_[rxUndo_.highIndex] = rxUndo_.high;
      rxUndo_.fallStored = rxUndo_.riseStored = false;
      return;
    }
    rxUndo_.lineUp = lineUp_;
    rxUndo_.write = pbWrite_;
    rxUndo_.lastPulse = rxLastPulse_;
    rxUndo_.capturing = rxCapturing_;
    rxUndo_.sync = lowBuf_[0];
    rxUndo_.firstHigh = hiBuf_[1];
    rxUndo_.riseStored = true;
    rxUndo_.fallStored = false;
    lineUp_ = now;
    if (width > 3650 && width < 4300) {
      // A new sync can also terminate the preceding candidate.
      if (rxCapturing_ && pbWrite_ >= 65 && pbWrite_ <= 75) {
        finishRxFrame();
        return;
      }
      rxCapturing_ = true;
      pbWrite_ = 1;
      lowBuf_[0] = width;
      hiBuf_[1] = 0;
      rxLastPulse_ = now;
    } else if (width > kDebounce && width < 1000) {
      if (!rxCapturing_)
        return;
      // 75 is the accepted frame limit, including sync. Never write past it.
      if (pbWrite_ >= 75) {
        pbWrite_ = 0;
        rxCapturing_ = false;
        return;
      }
      lowBuf_[pbWrite_] = width;
      pbWrite_ = pbWrite_ + 1;
      hiBuf_[pbWrite_] = 0;
      rxLastPulse_ = now;
    }
  } else {
    const unsigned long width = now - lineUp_;
    if (width < kDebounce) {
      if (rxUndo_.riseStored) {
        lineUp_ = rxUndo_.lineUp;
        pbWrite_ = rxUndo_.write;
        rxLastPulse_ = rxUndo_.lastPulse;
        rxCapturing_ = rxUndo_.capturing;
        lowBuf_[0] = rxUndo_.sync;
        hiBuf_[1] = rxUndo_.firstHigh;
      }
      rxUndo_.riseStored = rxUndo_.fallStored = false;
      return;
    }
    rxUndo_.lineDown = lineDown_;
    lineDown_ = now;
    rxUndo_.riseStored = rxUndo_.fallStored = false;
    if (rxCapturing_ && pbWrite_ < 75) {
      rxUndo_.highIndex = pbWrite_;
      rxUndo_.high = hiBuf_[pbWrite_];
      rxUndo_.fallStored = true;
      // Always invalidate an out-of-range HIGH, never keep a partial spike.
      hiBuf_[pbWrite_] = (width > kDebounce && width < 1000) ? width : 0;
    }
  }
}

//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
// Shutter command functions
//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++

/**
 * *******************************************************************
 * @brief   send channel commands (Up, DOWN, STOP, SHADE)
 * @param   cmd, channel
 * @return  none
 * *******************************************************************/
void JaroliftController::cmdChannel(commands cmd, uint8_t channel) {
  if (!initOK_ || !setChannelSerial(channel))
    return;

  switch (cmd) {
  case CMD_UP:
    button_ = FCT_CODE_UP;
    discL_ = discLowArr_[channel];
    discH_ = discHighArr_[channel];
    disc_ = (discL_ << 8) | (newSerial_ & 0xFF);
    generateKey();
    generateEncrypted();
    enterTx();
    if (!radioTx(2)) { // send command 2-times with same devCnt
      enterRx();
      return;
    }
    enterRx();
    updateDeviceCounter(true);
    break;

  case CMD_DOWN:
    button_ = FCT_CODE_DOWN;
    discL_ = discLowArr_[channel];
    discH_ = discHighArr_[channel];
    disc_ = (discL_ << 8) | (newSerial_ & 0xFF);
    generateKey();
    generateEncrypted();
    enterTx();
    if (!radioTx(2)) { // send command 2-times with same devCnt
      enterRx();
      return;
    }
    enterRx();
    updateDeviceCounter(true);
    break;

  case CMD_STOP:
    button_ = FCT_CODE_STOP;
    discL_ = discLowArr_[channel];
    discH_ = discHighArr_[channel];
    disc_ = (discL_ << 8) | (newSerial_ & 0xFF);
    generateKey();
    generateEncrypted();
    enterTx();
    if (!radioTx(2)) { // send command 2-times
      enterRx();
      return;
    }
    enterRx();
    updateDeviceCounter(true);
    break;

  case CMD_SHADE:
    button_ = FCT_CODE_STOP;
    discL_ = discLowArr_[channel];
    discH_ = discHighArr_[channel];
    disc_ = (discL_ << 8) | (newSerial_ & 0xFF);
    generateKey();
    generateEncrypted();
    enterTx();
    if (!radioTx(20)) { // send "continuos STOP"
      enterRx();
      return;
    }
    enterRx();
    updateDeviceCounter(true);
    break;

  case CMD_SET_SHADE:
    button_ = FCT_CODE_STOP;
    discL_ = discLowArr_[channel];
    discH_ = discHighArr_[channel];
    disc_ = (discL_ << 8) | (newSerial_ & 0xFF);
    generateKey();
    // send 4-times STOP
    for (int i = 0; i < 4; i++) {
      enterTx();
      generateEncrypted();
      if (!radioTx(1)) {
        enterRx();
        return;
      }
      updateDeviceCounter(true);
      enterRx();
      delay(300);
    }
    break;

  default:
    break;
  }
}

/**
 * *******************************************************************
 * @brief   send group commands (Up, DOWN, STOP, SHADE)
 * @param   cmd, channel
 * @return  none
 * *******************************************************************/
void JaroliftController::cmdGroup(commands cmd, uint16_t groupMask) {
  if (!initOK_)
    return;
  devCount_ = getDeviceCounter();
  newSerial_ = getSerial(0);

  switch (cmd) {
  case CMD_UP:
    button_ = FCT_CODE_UP;
    break;

  case CMD_DOWN:
    button_ = FCT_CODE_DOWN;
    break;

  case CMD_STOP:
  case CMD_SHADE:
    button_ = FCT_CODE_STOP;
    break;

  default:
    break;
  }

  discL_ = groupMask & 0x00FF;
  discH_ = (groupMask >> 8) & 0x00FF;
  disc_ = (discL_ << 8) | (newSerial_ & 0xFF);
  generateKey();
  generateEncrypted();
  enterTx();
  if (cmd == CMD_SHADE) {
    if (!radioTx(20)) { // send "continuos STOP"
      enterRx();
      return;
    }
  } else {
    if (!radioTx(2)) { // send command 2-times
      enterRx();
      return;
    }
  }

  enterRx();
  updateDeviceCounter(true);
}

/**
 * *******************************************************************
 * @brief   send command to learn a new shutter
 * @param   channel
 * @return  none
 * *******************************************************************/
void JaroliftController::cmdLearn(uint8_t channel) {
  if (!initOK_ || !setChannelSerial(channel))
    return;
  devCount_ = getDeviceCounter();
  button_ = config_.learnMode ? 0xA : 0x1;
  discL_ = discLowArr_[channel];
  discH_ = discHighArr_[channel];
  disc_ = (discL_ << 8) | (newSerial_ & 0xFF);
  generateKey();
  generateEncrypted();
  auto logLearn = [this, channel](const char *phase) {
    ESP_LOGI(TAG, "[KQ-TX] LEARN %s serial=%08lx channel=%u mask=%04x disc=%04x counter=%u button=%x hop=%08lx learnMode=%u",
             phase, (unsigned long)newSerial_, (unsigned int)(channel + 1),
             (unsigned int)((discH_ << 8) | discL_), (unsigned int)disc_,
             (unsigned int)devCount_, (unsigned int)button_, (unsigned long)encrypted_,
             (unsigned int)config_.learnMode);
#ifdef JAROLIFT_TX_KEY_DEBUG
    // Explicit local-debug opt-in: these logs disclose cryptographic keys.
    ESP_LOGD(TAG, "[KQ-TX] master=%08lx:%08lx devkey=%08lx:%08lx",
             (unsigned long)config_.masterMSB, (unsigned long)config_.masterLSB,
             (unsigned long)(uint32_t)deviceKeyMSB_, (unsigned long)(uint32_t)deviceKeyLSB_);
#endif
  };
  logLearn("start");
  enterTx();
  if (!radioTx(2)) {
    enterRx();
    return;
  }
  enterRx();
  updateDeviceCounter(true);
  if (config_.learnMode) {
    delay(1000);
    button_ = 0x4; // Stop
    generateEncrypted();
    logLearn("stop");
    enterTx();
    if (!radioTx(2)) {
      enterRx();
      return;
    }
    enterRx();
    updateDeviceCounter(true);
  }
}

/**
 * *******************************************************************
 * @brief   send command to unlearn a existing shutter
 * @details UP/DOWN -> 6x STOP -> UP
 * @param   channel
 * @return  none
 * *******************************************************************/
void JaroliftController::cmdUnlearn(uint8_t channel) {
  if (!initOK_ || !setChannelSerial(channel))
    return;
  devCount_ = getDeviceCounter();
  ESP_LOGD(TAG, "unlearn | Device Counter: %d | Serial: 0x%08llx", devCount_, newSerial_);
  discL_ = discLowArr_[channel];
  discH_ = discHighArr_[channel];
  disc_ = (discL_ << 8) | (newSerial_ & 0xFF);
  generateKey();
  generateEncrypted();
  enterTx();
  button_ = FCT_CODE_UPDOWN; // Up+Down
  if (!radioTx(2)) {
    enterRx();
    return;
  }
  enterRx();
  updateDeviceCounter(true);
  delay(300);
  for (int i = 0; i < 6; i++) {
    button_ = FCT_CODE_STOP; // 6x Stop
    enterTx();
    generateEncrypted();
    if (!radioTx(2)) {
      enterRx();
      return;
    }
    updateDeviceCounter(true);
    enterRx();
    delay(300);
  }
  button_ = FCT_CODE_UP; // UP
  enterTx();
  generateEncrypted();
  if (!radioTx(2)) {
    enterRx();
    return;
  }
  updateDeviceCounter(true);
  enterRx();
  updateDeviceCounter(false);
}

/**
 * *******************************************************************
 * @brief   send command to set the upper end point
 * @details UP/DOWN -> 2x STOP -> UP
 * @param   channel
 * @return  none
 * *******************************************************************/
void JaroliftController::cmdSetEndPointUp(uint8_t channel) {
  if (!initOK_ || !setChannelSerial(channel))
    return;
  devCount_ = getDeviceCounter();
  ESP_LOGD(TAG, "set upper end point | Device Counter: %d | Serial: 0x%08llx", devCount_, newSerial_);
  discL_ = discLowArr_[channel];
  discH_ = discHighArr_[channel];
  disc_ = (discL_ << 8) | (newSerial_ & 0xFF);
  generateKey();
  generateEncrypted();
  enterTx();
  button_ = FCT_CODE_UPDOWN; // Up+Down
  if (!radioTx(1)) {
    enterRx();
    return;
  }
  enterRx();
  updateDeviceCounter(true);
  delay(300);
  for (int i = 0; i < 2; i++) {
    button_ = FCT_CODE_STOP; // 2x Stop
    enterTx();
    generateEncrypted();
    if (!radioTx(1)) {
      enterRx();
      return;
    }
    updateDeviceCounter(true);
    enterRx();
    delay(300);
  }
  button_ = FCT_CODE_UP; // UP
  enterTx();
  generateEncrypted();
  if (!radioTx(1)) {
    enterRx();
    return;
  }
  updateDeviceCounter(true);
  enterRx();
}

/**
 * *******************************************************************
 * @brief   send command to delete the upper end point
 * @details UP/DOWN -> 2x STOP -> UP
 * @param   channel
 * @return  none
 * *******************************************************************/
void JaroliftController::cmdDeleteEndPointUp(uint8_t channel) {
  if (!initOK_ || !setChannelSerial(channel))
    return;
  devCount_ = getDeviceCounter();
  ESP_LOGD(TAG, "delete upper end point | Device Counter: %d | Serial: 0x%08llx", devCount_, newSerial_);
  discL_ = discLowArr_[channel];
  discH_ = discHighArr_[channel];
  disc_ = (discL_ << 8) | (newSerial_ & 0xFF);
  generateKey();
  generateEncrypted();
  enterTx();
  button_ = FCT_CODE_UPDOWN; // Up+Down
  if (!radioTx(1)) {
    enterRx();
    return;
  }
  enterRx();
  updateDeviceCounter(true);
  delay(300);
  for (int i = 0; i < 4; i++) {
    button_ = FCT_CODE_STOP; // 4x Stop
    enterTx();
    generateEncrypted();
    if (!radioTx(1)) {
      enterRx();
      return;
    }
    updateDeviceCounter(true);
    enterRx();
    delay(300);
  }
  button_ = FCT_CODE_UP; // UP
  enterTx();
  generateEncrypted();
  if (!radioTx(1)) {
    enterRx();
    return;
  }
  updateDeviceCounter(true);
  enterRx();
}

/**
 * *******************************************************************
 * @brief   send command to set the lower end point
 * @details UP/DOWN -> 2x STOP -> DOWN
 * @param   channel
 * @return  none
 * *******************************************************************/
void JaroliftController::cmdSetEndPointDown(uint8_t channel) {
  if (!initOK_ || !setChannelSerial(channel))
    return;
  devCount_ = getDeviceCounter();
  ESP_LOGD(TAG, "set lower end point | Device Counter: %d | Serial: 0x%08llx", devCount_, newSerial_);
  discL_ = discLowArr_[channel];
  discH_ = discHighArr_[channel];
  disc_ = (discL_ << 8) | (newSerial_ & 0xFF);
  generateKey();
  generateEncrypted();
  enterTx();
  button_ = FCT_CODE_UPDOWN; // Up+Down
  if (!radioTx(1)) {
    enterRx();
    return;
  }
  enterRx();
  updateDeviceCounter(true);
  delay(300);
  for (int i = 0; i < 2; i++) {
    button_ = FCT_CODE_STOP; // 2x Stop
    enterTx();
    generateEncrypted();
    if (!radioTx(1)) {
      enterRx();
      return;
    }
    updateDeviceCounter(true);
    enterRx();
    delay(300);
  }
  button_ = FCT_CODE_DOWN; // DOWN
  enterTx();
  generateEncrypted();
  if (!radioTx(1)) {
    enterRx();
    return;
  }
  updateDeviceCounter(true);
  enterRx();
}

/**
 * *******************************************************************
 * @brief   send command to delete the lower end point
 * @details UP/DOWN -> 2x STOP -> UP
 * @param   channel
 * @return  none
 * *******************************************************************/
void JaroliftController::cmdDeleteEndPointDown(uint8_t channel) {
  if (!initOK_ || !setChannelSerial(channel))
    return;
  devCount_ = getDeviceCounter();
  ESP_LOGD(TAG, "delete lower end point | Device Counter: %d | Serial: 0x%08llx", devCount_, newSerial_);
  discL_ = discLowArr_[channel];
  discH_ = discHighArr_[channel];
  disc_ = (discL_ << 8) | (newSerial_ & 0xFF);
  generateKey();
  generateEncrypted();
  enterTx();
  button_ = FCT_CODE_UPDOWN; // Up+Down
  if (!radioTx(1)) {
    enterRx();
    return;
  }
  enterRx();
  updateDeviceCounter(true);
  delay(300);
  for (int i = 0; i < 4; i++) {
    button_ = FCT_CODE_STOP; // 4x Stop
    enterTx();
    generateEncrypted();
    if (!radioTx(1)) {
      enterRx();
      return;
    }
    updateDeviceCounter(true);
    enterRx();
    delay(300);
  }
  button_ = FCT_CODE_DOWN; // DOWN
  enterTx();
  generateEncrypted();
  if (!radioTx(1)) {
    enterRx();
    return;
  }
  updateDeviceCounter(true);
  enterRx();
}

/**
 * *******************************************************************
 * @brief   process received data
 * @param   none
 * @return  none
 * *******************************************************************/
void JaroliftController::processRxData() {

  // check if RX-Buffer is full and start to decode
  if ((lowBuf_[0] > 3650 && lowBuf_[0] < 4300) && (pbWrite_ >= 65 && pbWrite_ <= 75)) {
    const unsigned int count = pbWrite_;
    unsigned int minLow = 4300, maxLow = 0, minHigh = 4300, maxHigh = 0;
    unsigned int invalid = 0, shortTotal = 0, longTotal = 0;
    for (unsigned int i = 1; i < count; ++i) {
      const unsigned int lo = lowBuf_[i], hi = hiBuf_[i];
      if (lo < minLow) minLow = lo;
      if (lo > maxLow) maxLow = lo;
      if (hi < minHigh) minHigh = hi;
      if (hi > maxHigh) maxHigh = hi;
      if (lo <= kDebounce || lo >= 1000 || hi <= kDebounce || hi >= 1000 || lo + hi < 900 || lo + hi > 1500)
        invalid++;
      shortTotal += lo < hi ? lo : hi;
      longTotal += lo > hi ? lo : hi;
    }
    // At carrier-off the final LOW can merge with the idle gap. Its HIGH
    // has already been measured at hiBuf_[count], but there is no next rising
    // edge to complete the pair. Decode that measured half-bit only for the
    // exact 72-bit boundary, and only if it clearly matches one pulse cluster.
    const unsigned int endHigh = hiBuf_[count];
    const unsigned int shortMean = shortTotal / (count - 1);
    const unsigned int longMean = longTotal / (count - 1);
    const bool shortMatch = endHigh > kDebounce && endHigh < 1000 &&
                            endHigh * 4 >= shortMean * 3 && endHigh * 4 <= shortMean * 5;
    const bool longMatch = endHigh > kDebounce && endHigh < 1000 &&
                           endHigh * 4 >= longMean * 3 && endHigh * 4 <= longMean * 5;
    const bool finalHighOnly = count == 72 && shortMatch != longMatch;
    const unsigned int bits = count - 1 + (finalHighOnly ? 1 : 0);
    const unsigned int tail = bits > 64 ? (bits - 64 > 8 ? 8 : bits - 64) : 0;
    if (rxLogFrame_)
      ESP_LOGD(TAG, "[KQ-RX] FRAME CAPTURED entries=%u sync=%u low=%u..%u high=%u..%u invalid=%u tail=%u end_high=%u final_high_only=%u",
               count, lowBuf_[0], minLow, maxLow, minHigh, maxHigh, invalid, tail, endHigh, finalHighOnly);
    if (invalid || (bits > 64 && bits < 72)) {
      if (rxLogFrame_) ESP_LOGD(TAG, "[KQ-RX] FRAME REJECTED: invalid pulse pairs or incomplete group bits");
      return;
    }
    const auto bitValue = [&](unsigned int index) {
      return finalHighOnly && index == count ? shortMatch : lowBuf_[index] >= hiBuf_[index];
    };

    // extract Hopcode (32 Bit)
    rxHopCode_ = 0;
    for (int i = 0; i < 32; i++) {
      if (!bitValue(i + 1))
        rxHopCode_ &= ~(uint32_t(1) << i);
      else
        rxHopCode_ |= (uint32_t(1) << i);
    }

    // extract Serial (28 Bit)
    rxSerial_ = 0;
    for (int i = 0; i < 28; i++) {
      if (!bitValue(i + 33))
        rxSerial_ &= ~(uint32_t(1) << i);
      else
        rxSerial_ |= (uint32_t(1) << i);
    }

    // extract function code (4 Bit)
    rxFunction_ = 0;
    for (int i = 0; i < 4; i++) {
      if (!bitValue(61 + i))
        rxFunction_ &= ~(uint32_t(1) << i);
      else
        rxFunction_ |= (uint32_t(1) << i);
    }
    // extract high disc - group bits (9-16 Bit)
    rxDiscH_ = 0;
    for (unsigned int i = 0; i < 8 && 65 + i <= bits; i++) {
      if (!bitValue(65 + i))
        rxDiscH_ &= ~(uint32_t(1) << i);
      else
        rxDiscH_ |= (uint32_t(1) << i);
    }

    rxKeyGen();
    uint32_t decoded = rxDecode();
    // Jarolift carries the serial's low byte inside the encrypted discriminator.
    // A damaged serial changes the decryption key; reject inconsistent results.
    if (((decoded >> 16) & 0xff) != (rxSerial_ & 0xff)) {
      if (rxLogFrame_)
        ESP_LOGD(TAG, "[KQ-RX] FRAME REJECTED: discriminator mismatch serial=%07lx decrypted=%08lx",
                 (unsigned long)rxSerial_, (unsigned long)decoded);
      return;
    }
    if (rxFunction_ == 0x4)
      steadyCount_++;
    else
      steadyCount_ = 0;
    if (steadyCount_ > 10 && steadyCount_ <= 40) {
      rxFunction_ = 0x3;
      steadyCount_ = 0;
    }

    // build channel information
    uint8_t ch_low = (decoded >> 24) & 0xFF;
    uint8_t ch_high = rxDiscH_ & 0xFF;
    uint16_t channel = (ch_high << 8) | ch_low;

    // callback function to receive information outside this library
    if (rxLogFrame_)
      ESP_LOGD(TAG, "[KQ-RX] FRAME DECODED hop=%08lx serial=%07lx function=%x decrypted=%08lx disc=%04x channel=%04x callback=%s",
               (unsigned long)rxHopCode_, (unsigned long)rxSerial_, rxFunction_,
               (unsigned long)decoded, (unsigned int)(decoded >> 16), channel,
               remoteCallback ? "registered" : "missing");
    if (remoteCallback)
      remoteCallback(rxSerial_, rxFunction_, channel);

    // reset variables
    rxDiscH_ = 0;
    rxHopCode_ = 0;
    rxFunction_ = 0;

  }
}

/**
 * *******************************************************************
 * @brief   reset and configure the CC1101 and attach the TX output
 * @param   none
 * @return  whether module and TX output are available
 * *******************************************************************/
bool JaroliftController::initRadio() {
  // init() writes the configured transmit power to the CC1101 PATABLE.
  cc1101_.setTxPowerAmp(PA_LongDistance);
  if (!cc1101_.init()) {
    ESP_LOGE(TAG, "Initialisation of the CC1101 module aborted!");
    return false;
  }
  cc1101_.setSyncWord(kSyncWord, false);
  cc1101_.setCarrierFreq(CFREQ_433);
  cc1101_.disableAddressCheck();
  initRmt();
  return rmtOK_;
}

/**
 * *******************************************************************
 * @brief   Setup function for jarolift controller
 * @param   none
 * @return  none
 * *******************************************************************/
void JaroliftController::begin() {
  initOK_ = false;
  lastTxOK_ = false;
  ESP_LOGI(TAG, "start CC1101 setup");
  EEPROM.begin(sizeof(devCount_));
  devCount_ = getDeviceCounter();

  cc1101_.setGPIO(gpio_.sck, gpio_.miso, gpio_.mosi, gpio_.cs, gpio_.gdo0);
  if (!initRadio())
    return;
  pinMode(gpio_.gdo2, INPUT_PULLUP);
  attachInterrupt(gpio_.gdo2, radioRxMeasureISR, CHANGE);

  enterRx();

  ESP_LOGD(TAG, "[KQ-RX] glitch filter <200 us; terminal HIGH decoding and discriminator check enabled");
  initOK_ = true;
}

/**
 * *******************************************************************
 * @brief   cyclic process of jarolift controller
 * @param   none
 * @return  none
 * *******************************************************************/
void JaroliftController::loop() {
  if (!initOK_)
    return;
  const unsigned long kqNow = millis();
  // End a silent frame too: completion must not depend on a subsequent edge.
  portENTER_CRITICAL(&rxMux_);
  if (!rxDataReady_ && rxCapturing_ && micros() - rxLastPulse_ > 3500)
    finishRxFrame();
  const bool ready = rxDataReady_;
  portEXIT_CRITICAL(&rxMux_);
  if (ready) {
    rxLogFrame_ = !rxLogStarted_ || kqNow - rxLogMs_ >= 1000;
    if (rxLogFrame_) {
      rxLogStarted_ = true;
      rxLogMs_ = kqNow;
    }
    processRxData();
    // Release on every decode outcome, including rejected frames.
    portENTER_CRITICAL(&rxMux_);
    pbWrite_ = 0;
    rxCapturing_ = false;
    lineUp_ = lineDown_ = rxLastPulse_ = 0;
    rxUndo_ = {};
    rxDataReady_ = false;
    portEXIT_CRITICAL(&rxMux_);
  }
}
