"""Compile actual board presets and LED control with fake pins, clock and services."""
from pathlib import Path
import subprocess
import tempfile

from host_helpers import ROOT, arduino_json_headers

ARDUINO = r"""
#pragma once
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>
#include <utility>
constexpr int HIGH = 1, LOW = 0, OUTPUT = 1;
inline unsigned long now = 0;
inline std::map<int, int> pins;
inline std::vector<std::pair<int, int>> writes;
inline unsigned long millis() { return now; }
inline void digitalWrite(int pin, int value) { pins[pin] = value; writes.emplace_back(pin, value); }
inline void pinMode(int, int) {}
"""

MAIN = r"""
#include <Arduino.h>
#include <config.h>
#include <hardware.h>
#include <basics.h>
#include <webUI.h>
#include <cassert>
#include <string>

s_config config;
bool setupMode = false;
bool radioReady = true, mqttConnected = true;
bool jaroRadioReady() { return radioReady; }
bool mqttIsConnected() { return mqttConnected; }
unsigned radioInitializations = 0, cancellations = 0;
void jaroliftSetup() { ++radioInitializations; }
void shutterPositionManual(uint16_t) { ++cancellations; }
REINIT_CALLBACK

void expectLed(OperatingState state, int green, int red) {
  assert(operatingState() == state);
  statusLedCyclic();
  assert(pins[10] == green && pins[43] == red);
}

int main() {
  jaroCmdReInit();
  assert(radioInitializations == 1 && cancellations == 1);
  setupMode = true;
  jaroCmdReInit();
  assert(radioInitializations == 1 && cancellations == 2);
  setupMode = false;
  config.jaro.masterMSB = 0x12345678;
  config.jaro.masterLSB = 0x87654321;
  config.jaro.serial = 0x123456;
  config.wifi.enable = true;
  wifi.connected = true;
  config.eth.enable = false;
  strcpy(config.eth.hostname, "unchanged");
  assert(!applyBoardPreset("unknown"));
#if !CONFIG_IDF_TARGET_ESP32S3
  assert(!boardPresetAvailable() && !applyBoardPreset("rf-gateway-433-v001"));
  assert(!boardPresetMatches());
  return 0;
#endif
  assert(applyBoardPreset("rf-gateway-433-v001"));
  assert(boardPresetMatches());
  assert(!config.eth.enable && std::string(config.eth.hostname) == "unchanged");
  assert(config.jaro.serial == 0x123456 && config.jaro.masterMSB == 0x12345678);
  assert(config.gpio.sck == 7 && config.gpio.mosi == 5 && config.gpio.miso == 4);
  assert(config.gpio.cs == 6 && config.gpio.gdo0 == 2 && config.gpio.gdo2 == 1);
  assert(config.eth.gpio_sck == 13 && config.eth.gpio_mosi == 9 && config.eth.gpio_miso == 44);
  assert(config.eth.gpio_cs == 8 && config.eth.gpio_irq == 11 && config.eth.gpio_rst == 12);
  config.gpio.gdo0 = 3;
  assert(!boardPresetMatches());
  assert(applyBoardPreset("rf-gateway-433-v001"));
  updateHardwareElements("applied");
  assert(webUI.last["preset"] == "rf-gateway-433-v001");
  assert(webUI.last["values"]["cfg_gpio_led_red"] == 43);
  assert(webUI.last["result"] == "applied");

  statusLedSetup();
  assert(pins[10] == 0 && pins[43] == 1); // Red during startup.
  expectLed(OperatingState::Ready, 1, 0);
  const auto count = writes.size();
  statusLedCyclic();
  assert(writes.size() == count); // No repeated GPIO writes for unchanged state.
  radioReady = false;
  expectLed(OperatingState::Radio, 0, 1);
  radioReady = true;
  config.jaro.masterMSB = 0;
  expectLed(OperatingState::Keys, 0, 1);
  config.jaro.masterMSB = 1;
  config.jaro.masterLSB = 0;
  expectLed(OperatingState::Keys, 0, 1);
  config.jaro.masterLSB = 1;
  config.jaro.serial = 0;
  expectLed(OperatingState::SerialNumber, 0, 1);
  config.jaro.serial = 0x1000000;
  expectLed(OperatingState::SerialNumber, 0, 1);
  config.jaro.serial = 0xffffff;
  wifi.connected = false;
  expectLed(OperatingState::Network, 0, 1);
  eth.connected = true;
  expectLed(OperatingState::Network, 0, 1); // Disabled interfaces don't count.
  config.eth.enable = true;
  expectLed(OperatingState::Ready, 1, 0);
  mqttConnected = false;
  expectLed(OperatingState::Ready, 1, 0); // Disabled MQTT is optional.
  config.mqtt.enable = true;
  expectLed(OperatingState::Mqtt, 0, 1);
  mqttConnected = true;
  expectLed(OperatingState::Ready, 1, 0);

  setupMode = true;
  radioReady = false;
  now = 0;
  expectLed(OperatingState::Setup, 1, 0);
  now = 499;
  expectLed(OperatingState::Setup, 1, 0);
  now = 500;
  expectLed(OperatingState::Setup, 0, 1);
  now = 1000;
  expectLed(OperatingState::Setup, 1, 0);
  now = UINT32_MAX;
  expectLed(OperatingState::Setup, 1, 0); // Wraparound does not stop blinking.
  config.gpio.led_setup = 15;
  config.gpio.led_red = 16;
  now = 1500;
  expectLed(OperatingState::Setup, 0, 1);
  assert(!pins.count(15) && !pins.count(16)); // New pins wait until restart.

  // Simulate fresh boots for legacy mode and disabled outputs.
  config.gpio.led_mode = 0;
  config.gpio.led_setup = 2;
  statusLedSetup();
  now = 0;
  statusLedCyclic();
  assert(pins[2] == 1);
  now = 100;
  statusLedCyclic();
  assert(pins[2] == 0);
  setupMode = false;
  statusLedCyclic();
  assert(pins[2] == 0);
  config.gpio.led_setup = -1;
  statusLedSetup();
  writes.clear();
  statusLedCyclic();
  assert(writes.empty());
}
"""


def main():
    with tempfile.TemporaryDirectory(prefix="jarolift-hardware-") as directory:
        path = Path(directory)
        (path / "driver").mkdir()
        (path / "Arduino.h").write_text(ARDUINO)
        (path / "driver/gpio.h").write_text("#define GPIO_IS_VALID_OUTPUT_GPIO(pin) ((pin) >= 0 && (pin) < 49)\n")
        (path / "basics.h").write_text("#pragma once\nstruct Network { bool connected = false; };\ninline Network wifi, eth;\n")
        (path / "mqtt.h").write_text("bool mqttIsConnected();\n")
        (path / "jarolift.h").write_text("bool jaroRadioReady();\n")
        (path / "webUI.h").write_text("""
#pragma once
#include <ArduinoJson.h>
struct WebUI {
  JsonDocument last;
  void wsUpdateWebJSON(JsonDocument &doc) { last.set(doc); }
};
inline WebUI webUI;
""")
        reinit = next(line for line in (ROOT / "src/jarolift.cpp").read_text().splitlines()
                      if line.startswith("void jaroCmdReInit()"))
        (path / "main.cpp").write_text(MAIN.replace("REINIT_CALLBACK", reinit))
        for s3 in (0, 1):
            binary = path / f"test-{s3}"
            subprocess.run([
                "c++", "-std=c++17", "-Wall", "-Wextra", f"-DCONFIG_IDF_TARGET_ESP32S3={s3}",
                f"-I{path}", f"-I{ROOT / 'include'}", f"-I{arduino_json_headers()}",
                str(ROOT / "src/hardware.cpp"), str(path / "main.cpp"), "-o", str(binary),
            ], check=True)
            subprocess.run([str(binary)], check=True)
    print("PASS: actual board preset, MCU restriction, operating states, LED priority/timing and boot-time pins.")


if __name__ == "__main__":
    main()
