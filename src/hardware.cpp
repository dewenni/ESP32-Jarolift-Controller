#include <Arduino.h>
#include <driver/gpio.h>
#include <basics.h>
#include <config.h>
#include <hardware.h>
#include <jarolift.h>
#include <mqtt.h>
#include <webUI.h>

namespace {
// RF-Gateway-433/GPIO.md, v0.0.1, verified upstream 2026-11-23.
constexpr s_cfg_gpio gatewayGpio{
    10, 1, 43,          // setup/green LED, two-colour mode, red LED
    2, 1, 7, 5, 4, 6}; // GDO0, GDO2, SCK, MOSI, MISO, CS
constexpr int ethPins[] = {13, 9, 44, 8, 11, 12}; // SCK, MOSI, MISO, CS, INT, RST
int greenPin = -1, redPin = -1;
bool dualLed = false;
int lastGreen = -1, lastRed = -1;

void writeLed(int pin, bool on, int &previous) {
  if (pin >= 0 && previous != int(on)) {
    digitalWrite(pin, on ? HIGH : LOW);
    previous = on;
  }
}
}

bool boardPresetAvailable() {
#if CONFIG_IDF_TARGET_ESP32S3
  return true;
#else
  return false;
#endif
}

bool boardPresetMatches() {
  const auto &g = config.gpio;
  const auto &p = gatewayGpio;
  const auto &e = config.eth;
  return boardPresetAvailable() && g.gdo0 == p.gdo0 && g.gdo2 == p.gdo2 &&
      g.sck == p.sck && g.mosi == p.mosi && g.miso == p.miso && g.cs == p.cs &&
      g.led_setup == p.led_setup && g.led_mode == p.led_mode && g.led_red == p.led_red &&
      e.gpio_sck == ethPins[0] && e.gpio_mosi == ethPins[1] && e.gpio_miso == ethPins[2] &&
      e.gpio_cs == ethPins[3] && e.gpio_irq == ethPins[4] && e.gpio_rst == ethPins[5];
}

bool applyBoardPreset(const char *id) {
  if (!boardPresetAvailable() || strcmp(id, "rf-gateway-433-v001") != 0) return false;
  config.gpio = gatewayGpio;
  config.eth.gpio_sck = ethPins[0];
  config.eth.gpio_mosi = ethPins[1];
  config.eth.gpio_miso = ethPins[2];
  config.eth.gpio_cs = ethPins[3];
  config.eth.gpio_irq = ethPins[4];
  config.eth.gpio_rst = ethPins[5];
  return true;
}

void updateHardwareElements(const char *result) {
  JsonDocument doc;
  doc["type"] = "gpioSettings";
  if (result) doc["result"] = result;
  doc["available"] = boardPresetAvailable();
  doc["preset"] = boardPresetMatches() ? "rf-gateway-433-v001" : "custom";
  auto values = doc["values"].to<JsonObject>();
  values["cfg_gpio_gdo0"] = config.gpio.gdo0;
  values["cfg_gpio_gdo2"] = config.gpio.gdo2;
  values["cfg_gpio_sck"] = config.gpio.sck;
  values["cfg_gpio_mosi"] = config.gpio.mosi;
  values["cfg_gpio_miso"] = config.gpio.miso;
  values["cfg_gpio_cs"] = config.gpio.cs;
  values["cfg_gpio_led_setup"] = config.gpio.led_setup;
  values["cfg_gpio_led_mode"] = config.gpio.led_mode;
  values["cfg_gpio_led_red"] = config.gpio.led_red;
  values["cfg_eth_gpio_sck"] = config.eth.gpio_sck;
  values["cfg_eth_gpio_mosi"] = config.eth.gpio_mosi;
  values["cfg_eth_gpio_miso"] = config.eth.gpio_miso;
  values["cfg_eth_gpio_cs"] = config.eth.gpio_cs;
  values["cfg_eth_gpio_irq"] = config.eth.gpio_irq;
  values["cfg_eth_gpio_rst"] = config.eth.gpio_rst;
  webUI.wsUpdateWebJSON(doc);
}

OperatingState operatingState() {
  if (setupMode) return OperatingState::Setup;
  if (!jaroRadioReady()) return OperatingState::Radio;
  if (!config.jaro.masterMSB || !config.jaro.masterLSB) return OperatingState::Keys;
  if (!config.jaro.serial || config.jaro.serial > 0xffffff) return OperatingState::SerialNumber;
  if (!((config.wifi.enable && wifi.connected) || (config.eth.enable && eth.connected)))
    return OperatingState::Network;
  if (config.mqtt.enable && !mqttIsConnected()) return OperatingState::Mqtt;
  return OperatingState::Ready;
}

void statusLedSetup() {
  lastGreen = lastRed = -1;
  // Capture boot-time pins. Edited GPIOs must never take effect before restart.
  dualLed = config.gpio.led_mode == 1;
  greenPin = config.gpio.led_setup;
  redPin = dualLed ? config.gpio.led_red : -1;
  if (!GPIO_IS_VALID_OUTPUT_GPIO(greenPin)) greenPin = -1;
  if (!GPIO_IS_VALID_OUTPUT_GPIO(redPin) || redPin == greenPin) redPin = -1;
  if (greenPin >= 0) { digitalWrite(greenPin, LOW); pinMode(greenPin, OUTPUT); }
  if (redPin >= 0) { digitalWrite(redPin, HIGH); pinMode(redPin, OUTPUT); }
}

void statusLedCyclic() {
  const auto state = operatingState();
  if (!dualLed) {
    // Keep the existing single-colour setup indication.
    writeLed(greenPin, setupMode && millis() % 600 < 100, lastGreen);
    return;
  }
  const bool green = state == OperatingState::Setup ? millis() % 1000 < 500 : state == OperatingState::Ready;
  // Turn the previous colour off first to avoid a mixed colour on transitions.
  if (green) { writeLed(redPin, false, lastRed); writeLed(greenPin, true, lastGreen); }
  else { writeLed(greenPin, false, lastGreen); writeLed(redPin, true, lastRed); }
}
