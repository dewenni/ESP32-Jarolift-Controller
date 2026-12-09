#pragma once
#include <message.h>
#include <positionModel.h>
#include <remoteMapping.h>
#include <stdint.h>

/*-------------------------------------------------------------------------------
General Configuration
--------------------------------------------------------------------------------*/
#define VERSION "v2.1.0" // internal program version

#define WIFI_RECONNECT 30000     // Delay between wifi reconnection tries
#define MQTT_RECONNECT 10000     // Delay between mqtt reconnection tries
#define MQTT_RETRY_MAX 6         // cap reconnect backoff at 60 seconds
#define WIFI_RETRY_HARD_RESET 10 // reset WiFi stack after ~5 minutes
#define WIFI_RETRY_REBOOT 60     // reboot only after ~30 minutes offline

// Each emulated remote has its own 24-bit base serial and device counter and
// sends on up to 16 channels. A shutter is one channel of one remote. Shutter
// numbers (1-based in MQTT, Home Assistant, homee and telnet) are independent
// of the remote, so shutters 1-16 of older configurations keep their numbers.
#define MAX_REMOTES 12
#define REMOTE_CHANNELS 16
#define MAX_SHUTTERS 32
#define MAX_GROUPS 12
#define MAX_TIMERS 6

// One bit per shutter index (not per remote channel).
typedef uint32_t ShutterMask;
constexpr ShutterMask shutterBit(uint8_t shutter) { return ShutterMask(1) << shutter; }
constexpr ShutterMask ALL_SHUTTERS = 0xFFFFFFFFUL;

struct s_cfg_remote {
  char name[32]{"\0"};
  uint32_t serial; // 24-bit base serial
};

struct s_cfg_jaro {
  unsigned long masterMSB;
  unsigned long masterLSB;
  bool learn_mode;
  s_cfg_remote remote[MAX_REMOTES];
  char ch_name[MAX_SHUTTERS][64]{"\0"};
  bool ch_enable[MAX_SHUTTERS];
  uint8_t ch_remote[MAX_SHUTTERS];  // 0 .. MAX_REMOTES-1
  uint8_t ch_channel[MAX_SHUTTERS]; // 0 .. REMOTE_CHANNELS-1
  char grp_name[MAX_GROUPS][64]{"\0"};
  bool grp_enable[MAX_GROUPS];
  ShutterMask grp_mask[MAX_GROUPS];
};

struct s_cfg_timer {
  bool enable;          // Timer enable
  uint8_t type;         // 0 = fixed time, 2 = sunrise, 3 = sunset
  char time_value[6];   // fixed Time value (hh:mm)
  int16_t offset_value; // offset value in minutes for sunrise/sunset
  uint8_t cmd;          // 0 = up, 1 = down, 2=shade
  bool monday;
  bool tuesday;
  bool wednesday;
  bool thursday;
  bool friday;
  bool saturday;
  bool sunday;
  ShutterMask grp_mask; // included shutters
  bool use_min_time;
  char min_time_value[6]; // fixed Time value (hh:mm)
  bool use_max_time;
  char max_time_value[6]; // fixed Time value (hh:mm)
};

struct s_cfg_geo {
  float latitude;
  float longitude;
};

struct s_cfg_wifi {
  bool enable = false;
  char ssid[128];
  char bssid[18] = {}; // Empty = automatic access point selection
  char password[128];
  char hostname[128];
  bool static_ip = false;
  char ipaddress[17];
  char subnet[17];
  char gateway[17];
  char dns[17];
};

// Ethernet controller: W5500 on its own SPI bus, or an RMII PHY (LAN8720) on the
// internal EMAC of the classic ESP32. LAN8720 defaults match the Olimex ESP32-POE.
enum : uint8_t { ETH_TYPE_W5500 = 0, ETH_TYPE_LAN8720 = 1 };

struct s_cfg_eth {
  bool enable = false;
  uint8_t type = ETH_TYPE_W5500;
  int phy_addr = 0;
  int gpio_power = 12;
  int gpio_mdc = 23;
  int gpio_mdio = 18;
  uint8_t clk_mode = 3; // 0 = GPIO0 in, 1 = GPIO0 out, 2 = GPIO16 out, 3 = GPIO17 out
  char hostname[128];
  bool static_ip = false;
  char ipaddress[17];
  char subnet[17];
  char gateway[17];
  char dns[17];
  int gpio_sck;
  int gpio_mosi;
  int gpio_miso;
  int gpio_cs;
  int gpio_irq;
  int gpio_rst;
};

struct s_cfg_mqtt {
  bool enable;
  char server[128];
  char user[128];
  char password[128];
  char topic[128];
  uint16_t port = 1883;
  bool ha_enable;
  char ha_topic[64];
  char ha_device[32];
};

struct s_cfg_ntp {
  bool enable = true;
  char server[128] = {"de.pool.ntp.org"};
  char tz[128] = {"CET-1CEST,M3.5.0,M10.5.0/3"};
};

struct s_cfg_gpio {
  int led_setup;
  int gdo0; // TX
  int gdo2; // RX
  int sck;
  int mosi;
  int miso;
  int cs;
};

struct s_cfg_auth {
  bool enable = true;
  char user[64];
  char password[64];
};

struct s_cfg_service {
  bool telnet_enable = false;
  char password[64] = {};
};

struct s_cfg_log {
  bool enable = true;
  int level = 3;
  int order = 0;
};

struct s_cfg_homee {
  bool enable;
  bool thirdPosition;
};

struct s_cfg_position {
  bool enable = false;
  bool reference = true;
  PositionCalibration calibration[MAX_SHUTTERS];
};

struct s_config {
  int version;
  int lang;
  s_cfg_wifi wifi;
  s_cfg_eth eth;
  s_cfg_mqtt mqtt;
  s_cfg_ntp ntp;
  s_cfg_gpio gpio;
  s_cfg_auth auth;
  s_cfg_service service;
  s_cfg_log log;
  s_cfg_jaro jaro;
  RemoteMapping remoteMappings[REMOTE_MAPPING_LIMIT];
  s_cfg_position position;
  s_cfg_timer timer[MAX_TIMERS];
  s_cfg_geo geo;
  s_cfg_homee homee;
};

extern s_config config;
extern bool setupMode;

// Setup credentials are independent of config.json; normal WebUI credentials
// and the separately stored service password have no shared fallback.
const char *devicePassword();
const char *deviceUsername();
const char *servicePassword();
bool serviceAccessEnabled();
void configSetup();
void configCyclic();
void configSaveToFile();
void configLoadFromFile();
void configInitValue();
void configGPIO();
int setupLedPin();