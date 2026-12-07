#include <Arduino.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <basics.h>
#include <config.h>
#include <language.h>
#include <message.h>
#include <initializer_list>
#include <new>
#include <shutterPosition.h>

/* D E C L A R A T I O N S ****************************************************/

/**
 * V1: Initial version of dewenni.
 * V2: Added min/max times for timers.
 * V3: Added homee integration enable flag.
 * V4: Added homee 3rd position (generic node profile) toggle.
 * V5: optional calibrated shutter positioning. Older files default to disabled.
 * V6: exact remote signals.
 * V7: learned source bits and automatic groups.
 * V8: 24-bit Jarolift base serial with a 4-bit channel index.
 * V9: several remotes (own serial and counter each); shutters reference
 *     remote and channel; 32-bit shutter masks for groups, timers and mappings.
 */

const int CFG_VERSION = 9;

char filename[24] = {"/config.json"};
bool setupMode;
bool configInitDone = false;
static bool configSavePending = false;
static const char *configRecoveryFile = nullptr;
static const char *CONFIG_TMP_FILENAME = "/config.json.tmp";

// Close every handle before rename. Reject valid JSON scalars/arrays as config.
static bool readConfigDocument(const char *path, JsonDocument &doc) {
  doc.clear();
  File file = LittleFS.open(path, FILE_READ);
  if (!file)
    return false;
  const DeserializationError error = deserializeJson(doc, file);
  file.close();
  return !error && doc.is<JsonObject>();
}

static bool loadConfigDocument(JsonDocument &doc) {
  configRecoveryFile = nullptr;
  if (readConfigDocument(filename, doc))
    return true;
  // EspWebUI uses .upload; older firmware may leave .tmp after a failed save.
  const char *recoveryFiles[] = {CONFIG_TMP_FILENAME, "/config.json.upload"};
  for (const char *path : recoveryFiles) {
    if (!readConfigDocument(path, doc))
      continue;
    ESP_LOGW("CFG", "recovering configuration from %s", path);
    // LittleFS rename replaces the destination without deleting it first.
    configRecoveryFile = LittleFS.rename(path, filename) ? nullptr : path;
    if (configRecoveryFile != nullptr)
      ESP_LOGE("CFG", "config recovery rename failed; keeping recovery file");
    return true; // The parsed recovery document is usable even if rename fails.
  }
  return false;
}
unsigned long hashOld;
s_config config;
muTimer checkTimer = muTimer(); // timer to refresh other values
static const char *TAG = "CFG"; // LOG TAG
// Fixed recovery credentials, used exclusively in SetupMode.
static const char *DEFAULT_PASSWORD = "jarolift-2026!";

static const char *DEFAULT_USERNAME = "admin";

const char *devicePassword() { return setupMode ? DEFAULT_PASSWORD : config.auth.password; }
const char *deviceUsername() { return setupMode ? DEFAULT_USERNAME : config.auth.user; }
const char *servicePassword() { return setupMode ? DEFAULT_PASSWORD : config.service.password; }
bool serviceAccessEnabled() { return servicePassword()[0] != '\0'; }
char encrypted[256] = {0};
char decrypted[128] = {0};
const unsigned char key[16] = {0x6d, 0x79, 0x5f, 0x73, 0x65, 0x63, 0x75, 0x72, 0x65, 0x5f, 0x6b, 0x65, 0x79, 0x31, 0x32, 0x33};

/* P R O T O T Y P E S ********************************************************/
void checkGPIO();
void configInitValue();
void configFinalCheck();

/**
 * *******************************************************************
 * @brief   Setup for intitial configuration
 * @param   none
 * @return  none
 * *******************************************************************/
void configSetup() {
  // start Filesystem
  if (LittleFS.begin(true)) {
    ESP_LOGI(TAG, "LittleFS successfully started");
  } else {
    ESP_LOGE(TAG, "LittleFS error");
  }

  // load config from file
  configLoadFromFile();
  // check gpio
  checkGPIO();
  // check final settings
  configFinalCheck();
}

/**
 * *******************************************************************
 * @brief   check configured gpio
 * @param   none
 * @return  none
 * *******************************************************************/
#define MAX_GPIO 20
void checkGPIO() {
  short int usedGPIOs[MAX_GPIO];
  short int usedCount = 0;

  auto isDuplicate = [&usedGPIOs, &usedCount](int gpio) {
    if (gpio == -1)
      return false; // -1 ignore
    for (int i = 0; i < usedCount; ++i) {
      if (usedGPIOs[i] == gpio) {
        return true;
      }
    }
    if (usedCount < MAX_GPIO - 1) {
      usedGPIOs[usedCount++] = gpio;
    }
    return false;
  };

  bool invalidcc1101 = false;
  bool invalidETH = false;

  if (config.gpio.led_setup == 0) {
    config.gpio.led_setup = LED_BUILTIN;
  } else if (isDuplicate(config.gpio.led_setup)) {
    ESP_LOGE(TAG, "GPIO %d is used multiple times (led_setup)", config.gpio.led_setup);
  }

  // CC1101 GPIO
  if (config.gpio.gdo0 == 0) {
    config.gpio.gdo0 = 21;
    invalidcc1101 = true;
  } else if (isDuplicate(config.gpio.gdo0)) {
    ESP_LOGE(TAG, "GPIO %d is used multiple times (gpio.gdo0)", config.gpio.gdo0);
  }

  if (config.gpio.gdo2 == 0) {
    config.gpio.gdo2 = 22;
    invalidcc1101 = true;
  } else if (isDuplicate(config.gpio.gdo2)) {
    ESP_LOGE(TAG, "GPIO %d is used multiple times (gpio.gdo2)", config.gpio.gdo2);
  }

  if (config.gpio.cs == 0) {
    config.gpio.cs = 5;
    invalidcc1101 = true;
  } else if (isDuplicate(config.gpio.cs)) {
    ESP_LOGE(TAG, "GPIO %d is used multiple times (gpio.cs)", config.gpio.cs);
  }

  if (config.gpio.sck == 0) {
    config.gpio.sck = 18;
    invalidcc1101 = true;
  } else if (isDuplicate(config.gpio.sck)) {
    ESP_LOGE(TAG, "GPIO %d is used multiple times (gpio.sck)", config.gpio.sck);
  }

  if (config.gpio.miso == 0) {
    config.gpio.miso = 19;
    invalidcc1101 = true;
  } else if (isDuplicate(config.gpio.miso)) {
    ESP_LOGE(TAG, "GPIO %d is used multiple times (gpio.miso)", config.gpio.miso);
  }

  if (config.gpio.mosi == 0) {
    config.gpio.mosi = 23;
    invalidcc1101 = true;
  } else if (isDuplicate(config.gpio.mosi)) {
    ESP_LOGE(TAG, "GPIO %d is used multiple times (gpio.mosi)", config.gpio.mosi);
  }

  // Ethernet GPIO
  if (config.eth.enable && config.eth.type == ETH_TYPE_LAN8720) {
    // RMII data pins are fixed; the clock pin depends on the clock mode.
    static const int8_t clockPin[] = {0, 0, 16, 17};
    const int rmii[] = {19, 21, 22, 25, 26, 27, clockPin[config.eth.clk_mode & 3], config.eth.gpio_mdc, config.eth.gpio_mdio,
                        config.eth.gpio_power};
    for (int gpio : rmii) {
      if (isDuplicate(gpio)) {
        ESP_LOGE(TAG, "GPIO %d is used by Ethernet (LAN8720) and another function", gpio);
        invalidETH = true;
      }
    }
  } else { // W5500
    if (config.eth.gpio_cs == 0) {
      config.eth.gpio_cs = -1;
      invalidETH = true;
    } else if (isDuplicate(config.eth.gpio_cs)) {
      ESP_LOGE(TAG, "GPIO %d is used multiple times (eth.gpio_cs)", config.eth.gpio_cs);
    }

    if (config.eth.gpio_irq == 0) {
      config.eth.gpio_irq = -1;
      invalidETH = true;
    } else if (isDuplicate(config.eth.gpio_irq)) {
      ESP_LOGE(TAG, "GPIO %d is used multiple times (eth.gpio_irq)", config.eth.gpio_irq);
    }

    if (config.eth.gpio_miso == 0) {
      config.eth.gpio_miso = -1;
      invalidETH = true;
    } else if (isDuplicate(config.eth.gpio_miso)) {
      ESP_LOGE(TAG, "GPIO %d is used multiple times (eth.gpio_miso)", config.eth.gpio_miso);
    }

    if (config.eth.gpio_mosi == 0) {
      config.eth.gpio_mosi = -1;
      invalidETH = true;
    } else if (isDuplicate(config.eth.gpio_mosi)) {
      ESP_LOGE(TAG, "GPIO %d is used multiple times (eth.gpio_mosi)", config.eth.gpio_mosi);
    }

    if (config.eth.gpio_rst == 0) {
      config.eth.gpio_rst = -1;
      invalidETH = true;
    } else if (isDuplicate(config.eth.gpio_rst)) {
      ESP_LOGE(TAG, "GPIO %d is used multiple times (eth.gpio_rst)", config.eth.gpio_rst);
    }

    if (config.eth.gpio_sck == 0) {
      config.eth.gpio_sck = -1;
      invalidETH = true;
    } else if (isDuplicate(config.eth.gpio_sck)) {
      ESP_LOGE(TAG, "GPIO %d is used multiple times (eth.gpio_sck)", config.eth.gpio_sck);
    }
  }

  if (config.eth.enable && invalidETH) {
    ESP_LOGE(TAG, "invalid GPIO settings for Ethernet");
  }
  if (invalidcc1101) {
    ESP_LOGE(TAG, "invalid GPIO settings for CC1101");
  }
}

/**
 * *******************************************************************
 * @brief   init hash value
 * @param   none
 * @return  none
 * *******************************************************************/
void configHashInit() {
  hashOld = EspStrUtil::hash(&config, sizeof(s_config));
  configInitDone = true;
}

/**
 * *******************************************************************
 * @brief   cyclic function for configuration
 * @param   none
 * @return  none
 * *******************************************************************/
void configCyclic() {
  if (shutterPositionBusy())
    return; // Flash writes must not delay timed STOP commands.

  if (checkTimer.cycleTrigger(1000) && configInitDone) {
    unsigned long hashNew = EspStrUtil::hash(&config, sizeof(s_config));
    if (hashNew != hashOld || configSavePending) {
      configSaveToFile(); // The hash is committed only after a successful save.
    }
  }
}

/**
 * *******************************************************************
 * @brief   intitial configuration values
 * @param   none
 * @return  none
 * *******************************************************************/
/**
 * *******************************************************************
 * @brief   default remotes and shutter assignment: shutter i is channel
 *          i%16+1 of remote i/16+1, so files up to v8 keep shutters 1-16
 *          on the channels 1-16 of their only remote.
 * @param   none
 * @return  none
 * *******************************************************************/
static void jaroLayoutDefaults() {
  for (int i = 0; i < MAX_REMOTES; i++) {
    config.jaro.remote[i] = s_cfg_remote{};
    snprintf(config.jaro.remote[i].name, sizeof(config.jaro.remote[i].name), "Remote %d", i + 1);
  }
  for (int i = 0; i < MAX_SHUTTERS; i++) {
    config.jaro.ch_remote[i] = i / REMOTE_CHANNELS;
    config.jaro.ch_channel[i] = i % REMOTE_CHANNELS;
  }
}

void configInitValue() {
  // Reconstruct in place: assignment would create a full s_config on the stack.
  config.~s_config();
  new (&config) s_config{};
  config.version = CFG_VERSION;

  // Logger
  config.log.level = 4;

  // WiFi
  config.wifi.enable = true;
  snprintf(config.wifi.hostname, sizeof(config.wifi.hostname), "ESP32-Jarolift");

  // MQTT
  config.mqtt.port = 1883;
  config.mqtt.enable = false;
  snprintf(config.mqtt.ha_topic, sizeof(config.mqtt.ha_topic), "homeassistant");
  snprintf(config.mqtt.ha_device, sizeof(config.mqtt.ha_device), "jarolift");

  // NTP
  snprintf(config.ntp.server, sizeof(config.ntp.server), "de.pool.ntp.org");
  snprintf(config.ntp.tz, sizeof(config.ntp.tz), "CET-1CEST,M3.5.0,M10.5.0/3");
  config.ntp.enable = true;

  // language
  config.lang = 0;

  // gpio
  config.gpio.gdo0 = 21;
  config.gpio.gdo2 = 22;
  config.gpio.sck = 18;
  config.gpio.miso = 19;
  config.gpio.mosi = 23;
  config.gpio.cs = 5;
  config.gpio.led_setup = LED_BUILTIN;

#ifdef BOARD_OLIMEX_POE
  // Olimex ESP32-POE (env esp32-poe): Ethernet via LAN8720 instead of WiFi, so a
  // fresh device is reachable on the LAN. The CC1101 sits on the UEXT pins
  // because the default pins are used by the RMII interface. GDO2 on GPIO36
  // (input only) and MOSI on GPIO2 (strapping pin) are proven with this board.
  config.wifi.enable = false;
  config.eth.enable = true;
  config.eth.type = ETH_TYPE_LAN8720;
  snprintf(config.eth.hostname, sizeof(config.eth.hostname), "ESP32-Jarolift");
  config.gpio.sck = 14;
  config.gpio.miso = 15;
  config.gpio.mosi = 2;
  config.gpio.cs = 5;
  config.gpio.gdo0 = 4;
  config.gpio.gdo2 = 36;
  config.gpio.led_setup = -1; // no user LED; GPIO2 is MOSI
#endif

  jaroLayoutDefaults();

  // timer
  for (int i = 0; i < MAX_TIMERS; i++) {
    config.timer[i].use_min_time = false;
    config.timer[i].use_max_time = false;
    strncpy(config.timer[i].min_time_value, "", sizeof(config.timer[i].min_time_value));
    strncpy(config.timer[i].max_time_value, "", sizeof(config.timer[i].max_time_value));
  }
}

/**
 * *******************************************************************
 * @brief   save configuration to file
 * @param   none
 * @return  none
 * *******************************************************************/
void configSaveToFile() {
  configSavePending = true;
  if (shutterPositionBusy())
    return;
  // Do not truncate the only surviving copy if recovery could not be committed.
  if (configRecoveryFile != nullptr) {
    if (!LittleFS.rename(configRecoveryFile, filename)) {
      ESP_LOGE(TAG, "Failed to commit recovered configuration; keeping recovery file");
      return;
    }
    configRecoveryFile = nullptr;
  }

  const unsigned long savedHash = EspStrUtil::hash(&config, sizeof(s_config));
  const uint32_t baseSerial = config.jaro.remote[0].serial;
  JsonDocument doc; // reserviert 2048 Bytes für das JSON-Objekt

  doc["version"] = config.version;

  doc["lang"] = (config.lang);

  doc["wifi"]["enable"] = config.wifi.enable;
  doc["wifi"]["ssid"] = config.wifi.ssid;
  doc["wifi"]["bssid"] = config.wifi.bssid;

  if (EspStrUtil::encryptPassword(config.wifi.password, key, encrypted, sizeof(encrypted))) {
    doc["wifi"]["password"] = encrypted;
  } else {
    ESP_LOGE(TAG, "error encrypting WiFi Password");
  }

  doc["wifi"]["hostname"] = config.wifi.hostname;
  doc["wifi"]["static_ip"] = config.wifi.static_ip;
  doc["wifi"]["ipaddress"] = config.wifi.ipaddress;
  doc["wifi"]["subnet"] = config.wifi.subnet;
  doc["wifi"]["gateway"] = config.wifi.gateway;
  doc["wifi"]["dns"] = config.wifi.dns;

  doc["eth"]["enable"] = config.eth.enable;
  doc["eth"]["hostname"] = config.eth.hostname;
  doc["eth"]["static_ip"] = config.eth.static_ip;
  doc["eth"]["ipaddress"] = config.eth.ipaddress;
  doc["eth"]["subnet"] = config.eth.subnet;
  doc["eth"]["gateway"] = config.eth.gateway;
  doc["eth"]["dns"] = config.eth.dns;
  doc["eth"]["gpio_sck"] = config.eth.gpio_sck;
  doc["eth"]["gpio_mosi"] = config.eth.gpio_mosi;
  doc["eth"]["gpio_miso"] = config.eth.gpio_miso;
  doc["eth"]["gpio_cs"] = config.eth.gpio_cs;
  doc["eth"]["gpio_irq"] = config.eth.gpio_irq;
  doc["eth"]["gpio_rst"] = config.eth.gpio_rst;
  doc["eth"]["type"] = config.eth.type;
  doc["eth"]["phy_addr"] = config.eth.phy_addr;
  doc["eth"]["gpio_power"] = config.eth.gpio_power;
  doc["eth"]["gpio_mdc"] = config.eth.gpio_mdc;
  doc["eth"]["gpio_mdio"] = config.eth.gpio_mdio;
  doc["eth"]["clk_mode"] = config.eth.clk_mode;

  doc["mqtt"]["enable"] = config.mqtt.enable;
  doc["mqtt"]["server"] = config.mqtt.server;
  doc["mqtt"]["user"] = config.mqtt.user;

  if (EspStrUtil::encryptPassword(config.mqtt.password, key, encrypted, sizeof(encrypted))) {
    doc["mqtt"]["password"] = encrypted;
  } else {
    ESP_LOGE(TAG, "error encrypting mqtt Password");
  }

  doc["mqtt"]["topic"] = config.mqtt.topic;
  doc["mqtt"]["port"] = config.mqtt.port;
  doc["mqtt"]["ha_enable"] = config.mqtt.ha_enable;
  doc["mqtt"]["ha_topic"] = config.mqtt.ha_topic;
  doc["mqtt"]["ha_device"] = config.mqtt.ha_device;

  doc["homee"]["enable"] = config.homee.enable;
  doc["homee"]["thirdPosition"] = config.homee.thirdPosition;

  doc["ntp"]["enable"] = config.ntp.enable;
  doc["ntp"]["server"] = config.ntp.server;
  doc["ntp"]["tz"] = config.ntp.tz;

  doc["geo"]["latitude"] = config.geo.latitude;
  doc["geo"]["longitude"] = config.geo.longitude;

  doc["gpio"]["gdo0"] = config.gpio.gdo0;
  doc["gpio"]["gdo2"] = config.gpio.gdo2;
  doc["gpio"]["sck"] = config.gpio.sck;
  doc["gpio"]["miso"] = config.gpio.miso;
  doc["gpio"]["mosi"] = config.gpio.mosi;
  doc["gpio"]["cs"] = config.gpio.cs;
  doc["gpio"]["led_setup"] = config.gpio.led_setup;

  doc["service"]["telnet_enable"] = config.service.telnet_enable;
  if (config.service.password[0] == '\0') {
    doc["service"]["password"] = "";
  } else if (EspStrUtil::encryptPassword(config.service.password, key, encrypted, sizeof(encrypted))) {
    doc["service"]["password"] = encrypted;
  } else {
    ESP_LOGE(TAG, "Cannot encrypt service password; keeping previous config file");
    return;
  }

  doc["auth"]["enable"] = config.auth.enable;
  doc["auth"]["user"] = config.auth.user;
  doc["auth"]["password"] = config.auth.password;

  doc["logger"]["enable"] = config.log.enable;
  doc["logger"]["level"] = config.log.level;
  doc["logger"]["order"] = config.log.order;

  doc["position"]["enable"] = config.position.enable;
  doc["position"]["reference"] = config.position.reference;
  JsonArray calibration = doc["position"]["calibration"].to<JsonArray>();
  for (const auto &c : config.position.calibration) {
    JsonArray times = calibration.add<JsonArray>();
    for (auto t : c.up)
      times.add(t);
    for (auto t : c.down)
      times.add(t);
  }
  doc["jaro"]["masterMSB"] = config.jaro.masterMSB;
  doc["jaro"]["masterLSB"] = config.jaro.masterLSB;

  doc["jaro"]["learn_mode"] = config.jaro.learn_mode;
  // Firmware before v9 reads only this key: after an OTA rollback remote 1
  // (shutters 1-16) keeps its radio identity.
  doc["jaro"]["serial"] = config.jaro.remote[0].serial;

  JsonArray remotes = doc["jaro"]["remote"].to<JsonArray>();
  for (const auto &r : config.jaro.remote) {
    JsonObject remote = remotes.add<JsonObject>();
    remote["name"] = r.name;
    remote["serial"] = r.serial;
  }

  JsonArray ch_enable = doc["jaro"]["ch_enable"].to<JsonArray>();
  JsonArray ch_name = doc["jaro"]["ch_name"].to<JsonArray>();
  JsonArray ch_remote = doc["jaro"]["ch_remote"].to<JsonArray>();
  JsonArray ch_channel = doc["jaro"]["ch_channel"].to<JsonArray>();
  for (int i = 0; i < MAX_SHUTTERS; i++) {
    ch_enable.add(config.jaro.ch_enable[i]);
    ch_name.add(config.jaro.ch_name[i]);
    ch_remote.add(config.jaro.ch_remote[i]);
    ch_channel.add(config.jaro.ch_channel[i]);
  }

  JsonArray grp_enable = doc["jaro"]["grp_enable"].to<JsonArray>();
  JsonArray grp_name = doc["jaro"]["grp_name"].to<JsonArray>();
  JsonArray grp_mask = doc["jaro"]["grp_mask"].to<JsonArray>();
  for (int i = 0; i < MAX_GROUPS; i++) {
    grp_enable.add(config.jaro.grp_enable[i]);
    grp_name.add(config.jaro.grp_name[i]);
    grp_mask.add(config.jaro.grp_mask[i]);
  }

  remoteMappingSave(doc.as<JsonObject>());

  JsonArray timers = doc["timer"].to<JsonArray>();
  for (int i = 0; i < MAX_TIMERS; i++) {
    JsonObject timer = timers.add<JsonObject>();
    timer["enable"] = config.timer[i].enable;
    timer["type"] = config.timer[i].type;
    timer["time_value"] = config.timer[i].time_value;
    timer["offset_value"] = config.timer[i].offset_value;
    timer["cmd"] = config.timer[i].cmd;
    timer["monday"] = config.timer[i].monday;
    timer["tuesday"] = config.timer[i].tuesday;
    timer["wednesday"] = config.timer[i].wednesday;
    timer["thursday"] = config.timer[i].thursday;
    timer["friday"] = config.timer[i].friday;
    timer["saturday"] = config.timer[i].saturday;
    timer["sunday"] = config.timer[i].sunday;
    timer["grp_mask"] = config.timer[i].grp_mask;
    timer["use_min_time"] = config.timer[i].use_min_time;
    timer["use_max_time"] = config.timer[i].use_max_time;
    timer["min_time_value"] = config.timer[i].min_time_value;
    timer["max_time_value"] = config.timer[i].max_time_value;
  }

  if (doc.overflowed()) {
    ESP_LOGE(TAG, "Config JSON allocation failed; keeping previous file");
    return;
  }
  const size_t expected = measureJson(doc);
  File file = LittleFS.open(CONFIG_TMP_FILENAME, FILE_WRITE);
  if (!file) {
    ESP_LOGE(TAG, "Failed to create temporary config file");
    return;
  }
  const size_t written = serializeJson(doc, file);
  file.flush();
  file.close();
  if (written != expected || written == 0) {
    ESP_LOGE(TAG, "Incomplete config write; keeping previous file");
    LittleFS.remove(CONFIG_TMP_FILENAME);
    return;
  }

  // Re-read after close to catch truncated or invalid data before replacement.
  File check = LittleFS.open(CONFIG_TMP_FILENAME, FILE_READ);
  const bool complete = check && check.size() == expected;
  check.close();
  if (!complete || !readConfigDocument(CONFIG_TMP_FILENAME, doc) ||
      doc["version"] != config.version || doc["jaro"]["remote"][0]["serial"] != baseSerial) {
    ESP_LOGE(TAG, "Temporary config verification failed; keeping previous file");
    LittleFS.remove(CONFIG_TMP_FILENAME);
    return;
  }
  if (!LittleFS.rename(CONFIG_TMP_FILENAME, filename)) {
    ESP_LOGE(TAG, "Failed to replace config; keeping previous and temporary files");
    return;
  }

  configSavePending = false;
  hashOld = savedHash;
  ESP_LOGI(TAG, "config successfully saved to file: %s - Version: %i", filename, CFG_VERSION);
}

/**
 * *******************************************************************
 * @brief   load configuration from file
 * @param   none
 * @return  none
 * *******************************************************************/
void configLoadFromFile() {
  // Old configurations have no service section: keep these access paths off.
  config.service = s_cfg_service{};
  JsonDocument doc;
  const bool loaded = loadConfigDocument(doc);
  const int loadedVersion = loaded ? doc["version"].as<int>() : 0;
  if (!loaded) {
    ESP_LOGE(TAG, "SETUP-MODE-REASON: Failed to read file, using default configuration");
    configInitValue();
    setupMode = true;

  } else {

    config.lang = clampLanguageIndex(doc["lang"].as<long>());

    config.wifi.enable = doc["wifi"]["enable"];
    EspStrUtil::readJSONstring(config.wifi.ssid, sizeof(config.wifi.ssid), doc["wifi"]["ssid"]);
    EspStrUtil::readJSONstring(config.wifi.bssid, sizeof(config.wifi.bssid), doc["wifi"]["bssid"] | "");

    if (loadedVersion == 0) {
      EspStrUtil::readJSONstring(config.wifi.password, sizeof(config.wifi.password), doc["wifi"]["password"]);
    } else {
      EspStrUtil::readJSONstring(encrypted, sizeof(encrypted), doc["wifi"]["password"]);
      if (EspStrUtil::decryptPassword(encrypted, key, config.wifi.password, sizeof(config.wifi.password))) {
        // ESP_LOGD(TAG, "decrypted WiFi password: %s", config.wifi.password);
      } else {
        ESP_LOGE(TAG, "error decrypting WiFi password");
      }
    }

    EspStrUtil::readJSONstring(config.wifi.hostname, sizeof(config.wifi.hostname), doc["wifi"]["hostname"]);
    config.wifi.static_ip = doc["wifi"]["static_ip"];
    EspStrUtil::readJSONstring(config.wifi.ipaddress, sizeof(config.wifi.ipaddress), doc["wifi"]["ipaddress"]);
    EspStrUtil::readJSONstring(config.wifi.subnet, sizeof(config.wifi.subnet), doc["wifi"]["subnet"]);
    EspStrUtil::readJSONstring(config.wifi.gateway, sizeof(config.wifi.gateway), doc["wifi"]["gateway"]);
    EspStrUtil::readJSONstring(config.wifi.dns, sizeof(config.wifi.dns), doc["wifi"]["dns"]);

    config.eth.enable = doc["eth"]["enable"];
    EspStrUtil::readJSONstring(config.eth.hostname, sizeof(config.eth.hostname), doc["eth"]["hostname"]);
    config.eth.static_ip = doc["eth"]["static_ip"];
    EspStrUtil::readJSONstring(config.eth.ipaddress, sizeof(config.eth.ipaddress), doc["eth"]["ipaddress"]);
    EspStrUtil::readJSONstring(config.eth.ipaddress, sizeof(config.eth.ipaddress), doc["eth"]["ipaddress"]);
    EspStrUtil::readJSONstring(config.eth.subnet, sizeof(config.eth.subnet), doc["eth"]["subnet"]);
    EspStrUtil::readJSONstring(config.eth.gateway, sizeof(config.eth.gateway), doc["eth"]["gateway"]);
    EspStrUtil::readJSONstring(config.eth.dns, sizeof(config.eth.dns), doc["eth"]["dns"]);
    config.eth.gpio_sck = doc["eth"]["gpio_sck"];
    config.eth.gpio_mosi = doc["eth"]["gpio_mosi"];
    config.eth.gpio_miso = doc["eth"]["gpio_miso"];
    config.eth.gpio_cs = doc["eth"]["gpio_cs"];
    config.eth.gpio_irq = doc["eth"]["gpio_irq"];
    config.eth.gpio_rst = doc["eth"]["gpio_rst"];
    // Missing in older files: W5500 as before, LAN8720 pins of the Olimex ESP32-POE.
    const s_cfg_eth ethDefaults{};
    config.eth.type = doc["eth"]["type"] | ethDefaults.type;
    config.eth.phy_addr = doc["eth"]["phy_addr"] | ethDefaults.phy_addr;
    config.eth.gpio_power = doc["eth"]["gpio_power"] | ethDefaults.gpio_power;
    config.eth.gpio_mdc = doc["eth"]["gpio_mdc"] | ethDefaults.gpio_mdc;
    config.eth.gpio_mdio = doc["eth"]["gpio_mdio"] | ethDefaults.gpio_mdio;
    config.eth.clk_mode = doc["eth"]["clk_mode"] | ethDefaults.clk_mode;

    config.mqtt.enable = doc["mqtt"]["enable"];
    EspStrUtil::readJSONstring(config.mqtt.server, sizeof(config.mqtt.server), doc["mqtt"]["server"]);
    EspStrUtil::readJSONstring(config.mqtt.user, sizeof(config.mqtt.user), doc["mqtt"]["user"]);

    EspStrUtil::readJSONstring(config.mqtt.password, sizeof(config.mqtt.password), doc["mqtt"]["password"]);

    if (loadedVersion == 0) {
      EspStrUtil::readJSONstring(config.mqtt.password, sizeof(config.mqtt.password), doc["mqtt"]["password"]);
    } else {
      EspStrUtil::readJSONstring(encrypted, sizeof(encrypted), doc["mqtt"]["password"]);
      if (EspStrUtil::decryptPassword(encrypted, key, config.mqtt.password, sizeof(config.mqtt.password))) {
        // ESP_LOGD(TAG, "decrypted mqtt password: %s", config.mqtt.password);
      } else {
        ESP_LOGE(TAG, "error decrypting mqtt password");
      }
    }

    EspStrUtil::readJSONstring(config.mqtt.topic, sizeof(config.mqtt.topic), doc["mqtt"]["topic"]);
    config.mqtt.port = doc["mqtt"]["port"];
    config.mqtt.ha_enable = doc["mqtt"]["ha_enable"];
    EspStrUtil::readJSONstring(config.mqtt.ha_topic, sizeof(config.mqtt.ha_topic), doc["mqtt"]["ha_topic"]);
    EspStrUtil::readJSONstring(config.mqtt.ha_device, sizeof(config.mqtt.ha_device), doc["mqtt"]["ha_device"]);

    config.homee.enable = doc["homee"]["enable"];
    config.homee.thirdPosition = doc["homee"]["thirdPosition"];

    config.ntp.enable = doc["ntp"]["enable"];
    EspStrUtil::readJSONstring(config.ntp.server, sizeof(config.ntp.server), doc["ntp"]["server"]);
    EspStrUtil::readJSONstring(config.ntp.tz, sizeof(config.ntp.tz), doc["ntp"]["tz"]);

    config.geo.latitude = doc["geo"]["latitude"];
    config.geo.longitude = doc["geo"]["longitude"];

    config.gpio.led_setup = doc["gpio"]["led_setup"];
    config.gpio.gdo0 = doc["gpio"]["gdo0"];
    config.gpio.gdo2 = doc["gpio"]["gdo2"];
    config.gpio.sck = doc["gpio"]["sck"];
    config.gpio.miso = doc["gpio"]["miso"];
    config.gpio.mosi = doc["gpio"]["mosi"];
    config.gpio.cs = doc["gpio"]["cs"];

    config.service.telnet_enable = doc["service"]["telnet_enable"] | false;
    const char *serviceCipher = doc["service"]["password"] | "";
    if (serviceCipher[0] != '\0' && !EspStrUtil::decryptPassword(serviceCipher, key, config.service.password, sizeof(config.service.password))) {
      config.service.password[0] = '\0';
      ESP_LOGE(TAG, "Cannot decrypt service password; service access disabled");
    }

    config.auth.enable = doc["auth"]["enable"];
    config.auth.user[0] = '\0';
    config.auth.password[0] = '\0';
    EspStrUtil::readJSONstring(config.auth.user, sizeof(config.auth.user), doc["auth"]["user"]);
    EspStrUtil::readJSONstring(config.auth.password, sizeof(config.auth.password), doc["auth"]["password"]);

    config.log.enable = doc["logger"]["enable"];
    config.log.level = doc["logger"]["level"];
    config.log.order = doc["logger"]["order"];

    config.position = s_cfg_position{};
    config.position.enable = doc["position"]["enable"] | false;
    config.position.reference = doc["position"]["reference"] | true;
    for (uint8_t i = 0; i < MAX_SHUTTERS; ++i) {
      auto &c = config.position.calibration[i];
      for (uint8_t j = 0; j < 3; ++j) {
        c.up[j] = doc["position"]["calibration"][i][j] | uint32_t(0);
        c.down[j] = doc["position"]["calibration"][i][j + 3] | uint32_t(0);
      }
      if (!c.valid())
        c = PositionCalibration{};
    }
    config.jaro.masterMSB = doc["jaro"]["masterMSB"];
    config.jaro.masterLSB = doc["jaro"]["masterLSB"];
    // Up to v8 there was one remote: its serial becomes remote 1 and
    // shutters 1-16 keep channels 1-16 of that remote.
    jaroLayoutDefaults();
    const uint32_t storedSerial = loadedVersion < 9 ? doc["jaro"]["serial"].as<uint32_t>()
                                                    : doc["jaro"]["remote"][0]["serial"].as<uint32_t>();
    // Migrate serial numbers from before the v8 format change.
    if (loadedVersion < 8) {
      config.jaro.remote[0].serial = (storedSerial & 0x000FFFFFUL) << 4;
      ESP_LOGI(TAG, "Base serial migrated: 0x%06lx -> 0x%06lx",
               (unsigned long)storedSerial, (unsigned long)config.jaro.remote[0].serial);
      if (storedSerial > 0x000FFFFFUL)
        ESP_LOGW(TAG, "Legacy base serial exceeded 0x0FFFFF. Relearning may be required if used with firmware before v2.0.0.");
    } else {
      config.jaro.remote[0].serial = storedSerial & 0x00FFFFFFUL;
    }
    config.jaro.learn_mode = doc["jaro"]["learn_mode"];

    if (loadedVersion >= 9) {
      JsonArray remotes = doc["jaro"]["remote"].as<JsonArray>();
      for (int i = 0; i < MAX_REMOTES; i++) {
        EspStrUtil::readJSONstring(config.jaro.remote[i].name, sizeof(config.jaro.remote[0].name), remotes[i]["name"]);
        if (i > 0)
          config.jaro.remote[i].serial = remotes[i]["serial"].as<uint32_t>() & 0x00FFFFFFUL;
      }
      JsonArray ch_remote = doc["jaro"]["ch_remote"].as<JsonArray>();
      JsonArray ch_channel = doc["jaro"]["ch_channel"].as<JsonArray>();
      for (int i = 0; i < MAX_SHUTTERS; i++) {
        const uint8_t remote = ch_remote[i] | config.jaro.ch_remote[i];
        const uint8_t channel = ch_channel[i] | config.jaro.ch_channel[i];
        if (remote < MAX_REMOTES && channel < REMOTE_CHANNELS) {
          config.jaro.ch_remote[i] = remote;
          config.jaro.ch_channel[i] = channel;
        }
      }
    }

    // Older files have 16 shutters and 6 groups; missing entries keep their defaults.
    JsonArray ch_enable = doc["jaro"]["ch_enable"].as<JsonArray>();
    JsonArray ch_name = doc["jaro"]["ch_name"].as<JsonArray>();
    for (int i = 0; i < MAX_SHUTTERS; i++) {
      config.jaro.ch_enable[i] = ch_enable[i];
      EspStrUtil::readJSONstring(config.jaro.ch_name[i], sizeof(config.jaro.ch_name[0]), ch_name[i]);
    }
    JsonArray grp_enable = doc["jaro"]["grp_enable"].as<JsonArray>();
    JsonArray grp_name = doc["jaro"]["grp_name"].as<JsonArray>();
    JsonArray grp_mask = doc["jaro"]["grp_mask"].as<JsonArray>();
    for (int i = 0; i < MAX_GROUPS; i++) {
      config.jaro.grp_enable[i] = grp_enable[i];
      EspStrUtil::readJSONstring(config.jaro.grp_name[i], sizeof(config.jaro.grp_name[0]), grp_name[i]);
      config.jaro.grp_mask[i] = grp_mask[i].as<uint32_t>();
    }
    remoteMappingLoad(doc["remoteMappings"], loadedVersion);

    JsonArray timers = doc["timer"].as<JsonArray>();
    for (size_t i = 0; i < timers.size() && i < MAX_TIMERS; i++) { // Schleife über die Timer
      JsonObject timer = timers[i];
      config.timer[i].enable = timer["enable"];
      config.timer[i].type = timer["type"];
      EspStrUtil::readJSONstring(config.timer[i].time_value, sizeof(config.timer[i].time_value), timer["time_value"]);
      config.timer[i].offset_value = timer["offset_value"];
      config.timer[i].cmd = timer["cmd"];
      config.timer[i].monday = timer["monday"];
      config.timer[i].tuesday = timer["tuesday"];
      config.timer[i].wednesday = timer["wednesday"];
      config.timer[i].thursday = timer["thursday"];
      config.timer[i].friday = timer["friday"];
      config.timer[i].saturday = timer["saturday"];
      config.timer[i].sunday = timer["sunday"];
      config.timer[i].grp_mask = timer["grp_mask"].as<uint32_t>();
      config.timer[i].use_min_time = timer["use_min_time"];
      config.timer[i].use_max_time = timer["use_max_time"];
      EspStrUtil::readJSONstring(config.timer[i].min_time_value, sizeof(config.timer[i].min_time_value), timer["min_time_value"]);
      EspStrUtil::readJSONstring(config.timer[i].max_time_value, sizeof(config.timer[i].max_time_value), timer["max_time_value"]);
    }
  }

  if (config.auth.enable && (!config.auth.user[0] || !config.auth.password[0])) {
    ESP_LOGW(TAG, "Incomplete WebUI credentials: entering SetupMode for recovery");
    setupMode = true;
  }

  // From here on the in-memory serial is already in the current format.
  // Retrying a failed save must persist it with the current version as one file.
  config.version = CFG_VERSION;
  configHashInit();
  configSavePending = loadedVersion != CFG_VERSION || configRecoveryFile != nullptr;
  if (loadedVersion != CFG_VERSION) {
    configSaveToFile();
    if (!configSavePending && loaded)
      ESP_LOGI(TAG, "config file was updated from version %i to version: %i", loadedVersion, CFG_VERSION);
  } else {
    ESP_LOGD(TAG, "config file version %i was successfully loaded", loadedVersion);
  }
}

void configFinalCheck() {

  // check network settings
  if (strlen(config.wifi.ssid) == 0 && config.wifi.enable) {
    // no valid wifi setting => start AP-Mode
    ESP_LOGW(TAG, "SETUP-MODE-REASON: no valid wifi SSID set");
    setupMode = true;
  } else if (config.wifi.enable == false && config.eth.enable == false) {
    // no network enabled => start AP-Mode
    ESP_LOGW(TAG, "SETUP-MODE-REASON: WiFi and ETH disabled");
    setupMode = true;
  }

  // check log level
  setLogLevel(config.log.level);

  // check GIO for LED
  if (setupLedPin() >= 0) {
    pinMode(setupLedPin(), OUTPUT); // LED for Wifi-Status
  }
}

// GPIO of the setup-mode LED (0 or below = onboard LED), or -1 if that pin is
// wired to the CC1101, e.g. MOSI on GPIO2 at the Olimex ESP32-POE.
int setupLedPin() {
  const int led = config.gpio.led_setup <= 0 ? LED_BUILTIN : config.gpio.led_setup;
  for (int gpio : {config.gpio.sck, config.gpio.miso, config.gpio.mosi, config.gpio.cs, config.gpio.gdo0, config.gpio.gdo2}) {
    if (gpio == led)
      return -1;
  }
  return led;
}