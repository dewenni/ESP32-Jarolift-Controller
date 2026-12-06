"""Run configuration migration and the serial WebSocket callback with a fake filesystem."""
from pathlib import Path
import re
import subprocess
import tempfile

from host_helpers import ROOT, arduino_json_headers


ARDUINO = r"""
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#define ESP_LOGD(...) ((void)0)
#define ESP_LOGI(...) ((void)0)
#define ESP_LOGW(...) ((void)0)
#define ESP_LOGE(...) ((void)0)
constexpr int LED_BUILTIN = 2, OUTPUT = 1;
inline void pinMode(int, int) {}
"""

LITTLEFS = r"""
#pragma once
#include <algorithm>
#include <map>
#include <string>

constexpr char FILE_READ[] = "r", FILE_WRITE[] = "w";
struct File {
  std::string *data = nullptr;
  bool partialWrite = false;
  size_t offset = 0;
  explicit operator bool() const { return data != nullptr; }
  size_t size() const { return data->size(); }
  int read() { return offset < size() ? uint8_t((*data)[offset++]) : -1; }
  size_t readBytes(char *out, size_t count) {
    count = std::min(count, size() - offset);
    data->copy(out, count, offset);
    offset += count;
    return count;
  }
  size_t write(const uint8_t *bytes, size_t count) {
    if (partialWrite && count)
      --count;
    data->append(reinterpret_cast<const char *>(bytes), count);
    return count;
  }
  size_t write(uint8_t byte) { return write(&byte, 1); }
  void flush() {}
  void close() {}
};
struct FakeFS {
  std::map<std::string, std::string> files;
  bool failWriteOpen = false, partialWrite = false, failRename = false;
  unsigned renames = 0;
  bool begin(bool) { return true; }
  File open(const char *path, const char *mode) {
    if (*mode == 'w') {
      if (failWriteOpen)
        return {};
      return {&(files[path] = ""), partialWrite};
    }
    auto it = files.find(path);
    return it == files.end() ? File{} : File{&it->second};
  }
  bool rename(const char *source, const char *target) {
    auto it = files.find(source);
    if (failRename || it == files.end())
      return false;
    files[target] = it->second;
    files.erase(it);
    ++renames;
    return true;
  }
  void remove(const char *path) { files.erase(path); }
};
inline FakeFS LittleFS;
"""

BASICS = r"""
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
struct muTimer { bool cycleTrigger(unsigned) { return true; } };
namespace EspStrUtil {
inline unsigned long hash(const void *data, size_t size) {
  unsigned long result = 2166136261;
  const auto *bytes = static_cast<const uint8_t *>(data);
  for (size_t i = 0; i < size; ++i)
    result = (result ^ bytes[i]) * 16777619;
  return result;
}
inline bool copy(const char *input, const uint8_t *, char *output, size_t capacity) {
  return snprintf(output, capacity, "%s", input) < capacity;
}
inline auto encryptPassword = copy;
inline auto decryptPassword = copy;
inline void readJSONstring(char *output, size_t capacity, const char *text) {
  snprintf(output, capacity, "%s", text ? text : "");
}
}
"""

MAIN = r"""
#include <config.h>
#include <language.h>
#include <LittleFS.h>
#include <cassert>
#include <cstdlib>
#include <initializer_list>

constexpr char configPath[] = "/config.json", tempPath[] = "/config.json.tmp";
constexpr char uploadPath[] = "/config.json.upload";
static bool busy = false;
static unsigned radioInitializations = 0;
static uint8_t srvShutter = 0;
static JsonDocument mappings;
static int loadedMappingVersion = 0;

bool shutterPositionBusy() { return busy; }
void setLogLevel(uint8_t) {}
void remoteMappingLoad(JsonVariantConst data, int version) {
  loadedMappingVersion = version;
  mappings.set(data);
}
void remoteMappingSave(JsonObject root) { root["remoteMappings"].set(mappings.as<JsonVariantConst>()); }
void jaroCmdReInit() { ++radioInitializations; }
static unsigned counterRemote = 99, counterValue = 0;
void jaroCmdSetDevCnt(uint8_t remote, uint16_t value) { counterRemote = remote; counterValue = value; }
struct WebSocket {
  std::string inputValue;
  unsigned errors = 0;
  void wsUpdateWebText(const char *, const char *text, bool) { inputValue = text; }
  void wsUpdateWebText(const char *, long value, bool) { inputValue = std::to_string(value); }
  void wsShowInfoMsg(const char *) { ++errors; }
} webUI;

void webCallback(const char *elementId, const char *value) {
CALLBACKS
}

void put(const char *path, int version, uint32_t serial) {
  JsonDocument doc;
  doc["version"] = version;
  if (version < 9)
    doc["jaro"]["serial"] = serial;
  else
    doc["jaro"]["remote"][0]["serial"] = serial;
  doc["jaro"]["masterMSB"] = 0x23456789;
  doc["jaro"]["masterLSB"] = 0x87654321;
  doc["jaro"]["learn_mode"] = true;
  doc["jaro"]["ch_enable"][2] = true;
  doc["jaro"]["grp_mask"][0] = 0x8084;
  doc["remoteMappings"][0]["serial"] = 0x01234567;
  auto &file = LittleFS.files[path];
  file.clear();
  assert(serializeJson(doc, file));
}

void expectFile(const char *path, int version, uint32_t serial) {
  JsonDocument doc;
  assert(!deserializeJson(doc, LittleFS.files.at(path)));
  const JsonVariantConst stored = version < 9 ? JsonVariantConst(doc["jaro"]["serial"])
                                              : JsonVariantConst(doc["jaro"]["remote"][0]["serial"]);
  assert(doc["version"] == version && stored == serial);
  if (version >= 9)
    assert(doc["jaro"]["serial"] == serial); // Read by firmware before v9.
}

// A complete v8 file as written by v2.1.0: 16 shutters, 6 groups and 6 timers
// with 16-bit masks, calibration and a mapping. Everything must survive.
void expectFullV8Migration() {
  JsonDocument doc;
  doc["version"] = 8;
  doc["jaro"]["serial"] = 0x12DEA0;
  doc["jaro"]["masterMSB"] = 0x23456789;
  doc["jaro"]["masterLSB"] = 0x87654321;
  doc["jaro"]["learn_mode"] = true;
  for (int i = 0; i < 16; ++i) {
    doc["jaro"]["ch_enable"][i] = i % 3 != 1;
    doc["jaro"]["ch_name"][i] = std::string("Shutter ") + std::to_string(i + 1);
    doc["position"]["calibration"][i].to<JsonArray>();
    for (uint32_t t : {2400u, 15800u, 28600u, 12200u, 26400u, 29800u})
      doc["position"]["calibration"][i].add(i == 15 ? t : 0u);
  }
  doc["position"]["enable"] = true;
  doc["position"]["reference"] = false;
  for (int i = 0; i < 6; ++i) {
    doc["jaro"]["grp_enable"][i] = true;
    doc["jaro"]["grp_name"][i] = std::string("Group ") + std::to_string(i + 1);
    doc["jaro"]["grp_mask"][i] = i == 5 ? 0xFFFF : 0x8001 >> i;
    JsonObject timer = doc["timer"].add<JsonObject>();
    timer["enable"] = true;
    timer["type"] = 2;
    timer["offset_value"] = -15;
    timer["cmd"] = 1;
    timer["friday"] = true;
    timer["grp_mask"] = i == 5 ? 0xFFFF : 1 << i;
    timer["time_value"] = "07:30";
  }
  doc["remoteMappings"][0]["serial"] = 0x01234567;
  doc["remoteMappings"][0]["targets"] = 0x8000;
  auto &file = LittleFS.files[configPath];
  file.clear();
  assert(serializeJson(doc, file));

  configLoadFromFile();
  assert(config.version == 9 && config.jaro.remote[0].serial == 0x12DEA0);
  assert(!strcmp(config.jaro.remote[0].name, "Remote 1") && !strcmp(config.jaro.remote[11].name, "Remote 12"));
  for (int r = 1; r < MAX_REMOTES; ++r)
    assert(config.jaro.remote[r].serial == 0);
  for (int i = 0; i < MAX_SHUTTERS; ++i) {
    assert(config.jaro.ch_remote[i] == i / 16 && config.jaro.ch_channel[i] == i % 16);
    if (i < 16) {
      assert(config.jaro.ch_enable[i] == (i % 3 != 1));
      assert(std::string(config.jaro.ch_name[i]) == "Shutter " + std::to_string(i + 1));
    } else {
      assert(!config.jaro.ch_enable[i] && !config.position.calibration[i].valid());
    }
  }
  assert(config.position.enable && !config.position.reference);
  assert(config.position.calibration[15].valid() && !config.position.calibration[14].valid());
  for (int i = 0; i < MAX_GROUPS; ++i) {
    assert(config.jaro.grp_enable[i] == (i < 6));
    assert(config.jaro.grp_mask[i] == (i == 5 ? 0xFFFFu : i < 6 ? 0x8001u >> i : 0u));
  }
  assert(!strcmp(config.jaro.grp_name[5], "Group 6"));
  for (int i = 0; i < MAX_TIMERS; ++i) {
    const auto &t = config.timer[i];
    assert(t.enable && t.type == 2 && t.offset_value == -15 && t.cmd == 1 && t.friday && !t.monday);
    assert(t.grp_mask == (i == 5 ? 0xFFFFu : 1u << i) && !strcmp(t.time_value, "07:30"));
  }
  assert(mappings[0]["serial"] == 0x01234567 && mappings[0]["targets"] == 0x8000 && loadedMappingVersion == 8);

  // Saved as v9 with 12 remotes, 32 shutters and 12 groups; the old serial key
  // stays for firmware before v9 (OTA rollback).
  JsonDocument saved;
  assert(!deserializeJson(saved, LittleFS.files.at(configPath)));
  assert(saved["version"] == 9 && saved["jaro"]["serial"] == 0x12DEA0);
  assert(saved["jaro"]["remote"].size() == MAX_REMOTES && saved["jaro"]["remote"][0]["serial"] == 0x12DEA0);
  assert(saved["jaro"]["ch_name"].size() == MAX_SHUTTERS && saved["jaro"]["ch_remote"].size() == MAX_SHUTTERS);
  assert(saved["jaro"]["grp_mask"].size() == MAX_GROUPS && saved["timer"].size() == MAX_TIMERS);
  assert(saved["jaro"]["ch_name"][15] == "Shutter 16" && saved["timer"][5]["grp_mask"] == 0xFFFF);

  // Loading the migrated file again changes nothing.
  configLoadFromFile();
  assert(config.jaro.remote[0].serial == 0x12DEA0 && config.jaro.grp_mask[5] == 0xFFFF);
  assert(config.jaro.ch_channel[15] == 15 && config.jaro.ch_remote[16] == 1 && config.timer[3].grp_mask == 8);
}

void expectMigration(int version, uint32_t oldSerial, uint32_t newSerial) {
  put(configPath, version, oldSerial);
  unsigned renames = LittleFS.renames;
  configLoadFromFile();
  assert(config.version == 9 && config.jaro.remote[0].serial == newSerial);
  assert(config.position.reference);
  // The only remote of older files becomes remote 1; shutters keep its channels.
  for (uint8_t i = 0; i < MAX_SHUTTERS; ++i)
    assert(config.jaro.ch_remote[i] == i / 16 && config.jaro.ch_channel[i] == i % 16);
  for (uint8_t r = 1; r < MAX_REMOTES; ++r)
    assert(config.jaro.remote[r].serial == 0);
  assert(config.jaro.masterMSB == 0x23456789 && config.jaro.masterLSB == 0x87654321);
  assert(config.jaro.learn_mode && config.jaro.ch_enable[2] && config.jaro.grp_mask[0] == 0x8084);
  assert(mappings[0]["serial"] == 0x01234567 && loadedMappingVersion == version);
  expectFile(configPath, 9, newSerial);
  assert(LittleFS.renames == renames + 1);
  configLoadFromFile();
  configCyclic();
  assert(config.version == 9 && config.jaro.remote[0].serial == newSerial);
  assert(config.jaro.ch_enable[2] && config.jaro.grp_mask[0] == 0x8084);
  assert(LittleFS.renames == renames + 1);
}

int main() {
  configLoadFromFile(); // Fresh installation with no file.
  assert(setupMode && config.version == 9 && config.jaro.remote[0].serial == 0);
  expectFile(configPath, 9, 0);
  assert(config.position.reference); // Missing field keeps the established reference behavior.
  config.position.reference = false;
  configSaveToFile();
  config.position.reference = true;
  configLoadFromFile();
  assert(!config.position.reference);
  JsonDocument savedPosition;
  assert(!deserializeJson(savedPosition, LittleFS.files.at(configPath)));
  assert(savedPosition["position"]["reference"] == false);
  config.jaro.remote[0].serial = 0xABCDEF;
  configCyclic();
  configLoadFromFile();
  expectFile(configPath, 9, 0xABCDEF);

  // v9 round trip: further remotes, shutter assignment and 32-bit masks.
  config.jaro.remote[11].serial = 0x000A00;
  snprintf(config.jaro.remote[11].name, sizeof(config.jaro.remote[11].name), "Buero");
  config.jaro.ch_enable[31] = true;
  config.jaro.ch_remote[31] = 11;
  config.jaro.ch_channel[31] = 15;
  config.jaro.grp_mask[11] = 0x80000004;
  config.timer[5].grp_mask = 0x80000001;
  config.position.calibration[31] = PositionCalibration{{2400, 15800, 28600}, {12200, 26400, 29800}};
  configCyclic();
  config.jaro.remote[11] = s_cfg_remote{};
  config.jaro.ch_remote[31] = config.jaro.ch_channel[31] = 0;
  config.jaro.grp_mask[11] = config.timer[5].grp_mask = 0;
  configLoadFromFile();
  assert(config.jaro.remote[11].serial == 0x000A00 && !strcmp(config.jaro.remote[11].name, "Buero"));
  assert(config.jaro.ch_enable[31] && config.jaro.ch_remote[31] == 11 && config.jaro.ch_channel[31] == 15);
  assert(config.jaro.grp_mask[11] == 0x80000004 && config.timer[5].grp_mask == 0x80000001);
  assert(config.position.calibration[31].valid() && config.jaro.remote[0].serial == 0xABCDEF);
  {
    // Invalid assignments in a file keep the default channel of that shutter.
    JsonDocument doc;
    assert(!deserializeJson(doc, LittleFS.files.at(configPath)));
    doc["jaro"]["ch_remote"][31] = 12;
    doc["jaro"]["ch_channel"][30] = 16;
    LittleFS.files[configPath].clear();
    serializeJson(doc, LittleFS.files[configPath]);
    configLoadFromFile();
    assert(config.jaro.ch_remote[31] == 1 && config.jaro.ch_channel[31] == 15);
    assert(config.jaro.ch_remote[30] == 1 && config.jaro.ch_channel[30] == 14);
  }

  expectFullV8Migration();
  expectMigration(0, 0x012345, 0x123450);
  expectMigration(6, 0x0ABCDE, 0xABCDE0);
  expectMigration(7, 0x000000, 0x000000);
  expectMigration(7, 0x000001, 0x000010);
  expectMigration(7, 0x0FFFFF, 0xFFFFF0);
  expectMigration(7, 0x100000, 0x000000);
  expectMigration(7, 0x12DEAF, 0x2DEAF0);
  expectMigration(7, 0xFFFFFF, 0xFFFFF0);

  // Import replaces the main file before calling this same load entry point.
  expectMigration(7, 0xABCDEF, 0xBCDEF0);
  for (bool FakeFS::*failure : {&FakeFS::failWriteOpen, &FakeFS::partialWrite, &FakeFS::failRename}) {
    put(configPath, 7, 0x012345);
    LittleFS.*failure = true;
    configLoadFromFile();
    assert(config.version == 9 && config.jaro.remote[0].serial == 0x123450);
    expectFile(configPath, 7, 0x012345);
    // Another boot/load reads the old file and applies its migration once.
    configLoadFromFile();
    assert(config.jaro.remote[0].serial == 0x123450);
    LittleFS.*failure = false;
    configCyclic();
    expectFile(configPath, 9, 0x123450);
    assert(!LittleFS.files.count(tempPath));
  }

  for (const char *path : {tempPath, uploadPath}) {
    for (int version : {7, 8, 9}) {
      LittleFS.files[configPath] = "{ interrupted write";
      put(path, version, 0x001234);
      LittleFS.failRename = true;
      configLoadFromFile();
      const uint32_t serial = version == 7 ? 0x012340 : 0x001234;
      assert(config.version == 9 && config.jaro.remote[0].serial == serial);
      expectFile(path, version, 0x001234); // Only valid source survives a failed rename.
      LittleFS.failRename = false;
      configCyclic();
      expectFile(configPath, 9, serial);
      assert(!LittleFS.files.count(tempPath) && !LittleFS.files.count(uploadPath));
    }
  }
  put(configPath, 7, 0x100000);
  busy = true;
  configLoadFromFile();
  expectFile(configPath, 7, 0x100000);
  busy = false;
  configCyclic();
  expectFile(configPath, 9, 0);

  for (uint8_t r = 1; r < MAX_REMOTES; ++r)
    config.jaro.remote[r].serial = 0;
  webCallback("cfg_jaro_remote_0_serial", "abc");
  assert(config.jaro.remote[0].serial == 0xABC && radioInitializations == 1);
  for (const char *bad : {"", "0x123", " 001", "-0001", "+123", "123 ", "1000000", "0000000", "aBcD1g"}) {
    webCallback("cfg_jaro_remote_0_serial", bad);
    assert(config.jaro.remote[0].serial == 0xABC && radioInitializations == 1 && webUI.inputValue == "000abc");
  }
  assert(webUI.errors == 9);
  // A serial used by another remote is rejected; 000000 marks unused remotes.
  webCallback("cfg_jaro_remote_11_serial", "000ABC");
  assert(config.jaro.remote[11].serial == 0 && webUI.errors == 10 && webUI.inputValue == "000000");
  webCallback("cfg_jaro_remote_11_serial", "000A00");
  assert(config.jaro.remote[11].serial == 0xA00 && radioInitializations == 2);
  webCallback("cfg_jaro_remote_11_serial", "000000");
  webCallback("cfg_jaro_remote_0_serial", "fFfFfF");
  assert(config.jaro.remote[0].serial == 0xFFFFFF);
  webCallback("cfg_jaro_remote_0_serial", "000000");
  assert(config.jaro.remote[0].serial == 0 && config.jaro.remote[11].serial == 0 && radioInitializations == 5);
  webCallback("cfg_jaro_remote_12_serial", "000123");
  assert(radioInitializations == 5);
  webCallback("p12_jaro_devcnt_11", "4711");
  assert(counterRemote == 11 && counterValue == 4711);
  webCallback("cfg_jaro_remote_3_name", "Kueche");
  assert(!strcmp(config.jaro.remote[3].name, "Kueche"));
  configCyclic();
  configLoadFromFile();
  expectFile(configPath, 9, 0);
  assert(!strcmp(config.jaro.remote[3].name, "Kueche"));

  webCallback("p04_selected_shutter", "31");
  for (const char *bad : {"", "32", "256", "-256", "9999999999999999999999999", "1x"}) {
    webCallback("p04_selected_shutter", bad);
    assert(srvShutter == 31 && webUI.inputValue == "31");
  }
  webCallback("p04_selected_shutter", "0");
  assert(srvShutter == 0);
  puts("PASS: actual config migration to v9, remotes round trip, import, retries and recovery, zero serial and WebSocket validation.");
}
"""


def check_browser_input():
    source = (ROOT / "web/solid/src/settings.jsx").read_text(encoding="utf-8")
    field = re.search(r'<input\b(?:(?!/>).)*\bid=\{`cfg_jaro_remote_\$\{r\}_serial`\}(?:(?!/>).)*/>', source, re.S).group()
    assert 'data-length="6"' in field and 'pattern="[0-9a-fA-F]{1,6}"' in field
    assert not re.search(r'\b(onInput|maxlength)=', field)
    handler = re.search(r'\bonBlur=\{(.*?)\}\n', field).group(1)
    subprocess.run(["node", "-e", r"""
      const assert = require("node:assert/strict");
      const onBlur = new Function("formatHex", "return " + process.argv[1]);
      function exercise(value, accepted) {
        const input = { value };
        let formatted = false;
        onBlur(field => {
          formatted = true;
          field.value = field.value.padStart(6, "0").toLowerCase();
        })({ currentTarget: input });
        assert.equal(formatted, accepted);
        assert.equal(input.value, accepted ? value.padStart(6, "0").toLowerCase() : value);
      }
      for (const value of ["", "0x123", "abg", "1234567", " 1", "+123", "123 "])
        exercise(value, false);
      for (const value of ["0", "A", "Ab", "AbC", "00aB", "0ABCD", "FfFfFf"])
        exercise(value, true);
      console.log("PASS: serial field only formats valid input and passes invalid values through.");
    """, handler], check=True)


def main():
    check_browser_input()
    source = (ROOT / "src/webUIcallback.cpp").read_text()
    callbacks = []
    for start_text in ("  // Remotes 1-MAX_REMOTES", '  if (strcmp(elementId, "p04_selected_shutter") == 0) {'):
        start = source.index(start_text)
        stop = source.index("\n  }", start) + len("\n  }")
        callbacks.append(source[start:stop])

    with tempfile.TemporaryDirectory(prefix="jarolift-config-") as directory:
        path = Path(directory)
        (path / "Arduino.h").write_text(ARDUINO)
        (path / "LittleFS.h").write_text(LITTLEFS)
        (path / "basics.h").write_text(BASICS)
        (path / "shutterPosition.h").write_text("#pragma once\nbool shutterPositionBusy();\n")
        (path / "main.cpp").write_text(MAIN.replace("CALLBACKS", "\n".join(callbacks)))
        binary = path / "test"
        subprocess.run([
            "c++", "-std=c++17", f"-I{path}", f"-I{ROOT / 'include'}",
            f"-I{arduino_json_headers()}", str(ROOT / "src/config.cpp"),
            str(path / "main.cpp"), "-o", str(binary),
        ], check=True)
        subprocess.run([str(binary)], check=True)


if __name__ == "__main__":
    main()
