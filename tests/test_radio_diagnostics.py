"""Run the actual per-browser radio subscriptions with a fake clock and receiver."""
from pathlib import Path
import subprocess
import tempfile

from host_helpers import ROOT, arduino_json_headers

source = (ROOT / 'src/jarolift.cpp').read_text()
subscriptions = source[source.index('struct RadioListener {'):source.index('/**', source.index('static void sendRadioFrame'))]
fixture = r'''
#include <ArduinoJson.h>
#include <cassert>
#include <cstdint>
#include <vector>
constexpr int WEBUI_MAX_WS_CLIENT = 3;
uint32_t now = UINT32_MAX - 1000;
uint32_t millis() { return now; }
bool ready = false;
bool jaroRadioReady() { return ready; }
struct {
  bool enabled = false;
  void enableDiagnostics(bool value) { enabled = value; }
  int receivedButton() { return 4; }
  int frameBits() { return 72; }
  int syncUs() { return 4000; }
  int shortUs() { return 400; }
  int longUs() { return 800; }
  int frameRssi() { return 0; }
  int fixedPulse(unsigned index) { return index % 2 ? 400 : 800; }
} jarolift;
struct {
  std::vector<uint32_t> clients;
  JsonDocument last;
  bool wsSendClient(uint32_t client, JsonDocument &data) {
    clients.push_back(client);
    last = data;
    return client != 99;
  }
} webUI;
'''
checks = r'''
int main() {
  radioDiagnosticsCommand(1, "start");
  assert(!jarolift.enabled && !webUI.last["ready"].as<bool>());
  ready = true;
  radioDiagnosticsCommand(99, "start"); // lost acknowledgement
  assert(!jarolift.enabled);
  radioDiagnosticsCommand(0, "start");
  radioDiagnosticsCommand(0, "start");
  radioDiagnosticsCommand(1, "start");
  assert(jarolift.enabled);
  webUI.clients.clear();
  sendRadioFrame(0x01234567, 0x8001);
  assert(webUI.clients.size() == 2 && webUI.clients[0] != webUI.clients[1]);
  assert(webUI.last["serial"] == 0x01234567 && webUI.last["mask"] == 0x8001);
  assert(webUI.last["button"] == 4 && webUI.last["rssi"].isNull());
  assert(webUI.last["fixedUs"].size() == 64);
  radioDiagnosticsCommand(1, "stop");
  webUI.clients.clear();
  sendRadioFrame(0, 0);
  assert(webUI.clients.size() == 1 && webUI.clients[0] == 0);
  now += 119999;
  updateListeners();
  assert(jarolift.enabled);
  ++now;
  updateListeners();
  assert(!jarolift.enabled && webUI.last["recording"] == false);
  radioDiagnosticsCommand(2, "start");
  ready = false;
  updateListeners();
  assert(!jarolift.enabled && webUI.last["ready"] == false);
}
'''
with tempfile.TemporaryDirectory() as directory:
    cpp = Path(directory) / 'radio.cpp'
    cpp.write_text(fixture + subscriptions + checks)
    binary = cpp.with_suffix('')
    subprocess.run(['c++', '-std=c++17', '-I' + str(arduino_json_headers()),
                    str(cpp), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
