"""Exercise the actual bounded logger reader without ESP or network access."""
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / 'src/message.cpp').read_text()
header = (ROOT / 'include/message.h').read_text().replace(
    '#include <Arduino.h>', '#include <cstdint>').replace('#pragma once', '')


def function(name, text=source):
    match = re.search(
        r'^(?:static )?(?:void|uint32_t|int)\s+' + name + r'\([^;]*?\)\s*\{',
        text, re.M)
    start = match.start()
    opening = text.index('{', start)
    depth, end = 1, opening + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]


pending = re.search(
    r'struct PendingLogLine \{.*?static bool logRecording = true;', source, re.S).group(0)
telnet_source = (ROOT / 'src/telnet.cpp').read_text()
code = r'''
#include <algorithm>
#include <cassert>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>
HEADER
using TaskHandle_t = unsigned;
PENDING
TaskHandle_t currentTask = 1;
TaskHandle_t xTaskGetCurrentTaskHandle() { return currentTask; }
struct { bool serialStream = false; } telnetIF;
struct {
  std::vector<std::string> lines;
  void printf(const char *, ...) {}
  void println(const char *line) { lines.emplace_back(line); }
} telnet;
void telnetShell() {}
s_logdata logData{};
int logMux;
#define portENTER_CRITICAL(x) ((void)0)
#define portEXIT_CRITICAL(x) ((void)0)
FUNCTIONS
TELNET_READER
int main() {
  setenv("TZ", "UTC", 1); tzset();
  constexpr uint32_t newYear = 1798761600U; // 01.01.2027 00:00:00 UTC
  static_assert(MAX_LOG_LINES == 200);
  static_assert(LOG_TEXT_SIZE == 103 && sizeof(LogEntry) <= 108);
  static_assert(sizeof(logData.buffer) <= 21600);
  clearLogBuffer();
  LogBatch batch{};
  readLogBatch(true, 0, batch);
  assert(batch.reset && !batch.more && batch.count == 0);
  uint32_t first = batch.cursor;
  addLogBuffer("");
  assert(logRevision() == first);
  for (int i = 0; i < MAX_LOG_LINES; ++i) {
    char text[16]; snprintf(text, sizeof(text), "%03d", i);
    storeLogLine(text, newYear - 1);
  }
  assert(logData.lastLine == 0 && logData.count == MAX_LOG_LINES);
  telnet.lines.clear(); readLogger();
  assert(telnet.lines.size() == MAX_LOG_LINES + 2);
  assert(telnet.lines.front() == "<LOG-Begin>" && telnet.lines.back() == "<LOG-END>");
  assert(telnet.lines[1] == "31.12 23:59:59  000");
  assert(telnet.lines[MAX_LOG_LINES] == "31.12 23:59:59  199");
  uint32_t cursor = first;
  unsigned received = 0;
  do {
    readLogBatch(received == 0, cursor, batch);
    assert(batch.reset == (received == 0) && batch.count <= LOG_BATCH_LINES);
    for (unsigned i = 0; i < batch.count; ++i) {
      char expected[32]; snprintf(expected, sizeof(expected), "31.12 23:59:59  %03u", received++);
      assert(strcmp(batch.entries[i], expected) == 0);
    }
    cursor = batch.cursor;
  } while (batch.more);
  assert(received == MAX_LOG_LINES && cursor == logRevision());
  readLogBatch(false, cursor, batch);
  assert(!batch.reset && !batch.more && batch.count == 0);
  addLogBuffer("next");
  readLogBatch(false, cursor, batch);
  assert(!batch.reset && batch.count == 1 && strstr(batch.entries[0], "  next"));
  readLogBatch(true, 0, batch);
  assert(batch.reset && strcmp(batch.entries[0], "31.12 23:59:59  001") == 0);
  readLogBatch(false, first, batch);
  assert(batch.reset && batch.more); // stale cursor after ring overwrite
  cursor = logRevision(); clearLogBuffer();
  readLogBatch(false, cursor, batch);
  assert(batch.reset && batch.count == 0 && !batch.more);
  cursor = batch.cursor; addLogBuffer("after clear");
  readLogBatch(false, cursor, batch);
  assert(!batch.reset && batch.count == 1 && strstr(batch.entries[0], "  after clear"));
  clearLogBuffer(); logData.revision = UINT32_MAX;
  cursor = logRevision(); addLogBuffer("wrapped");
  readLogBatch(false, cursor, batch);
  assert(!batch.reset && batch.cursor == 0 && batch.count == 1);
  addLogBuffer("second");
  readLogBatch(false, cursor, batch);
  assert(!batch.reset && batch.cursor == 1 && batch.count == 2);

  clearLogBuffer();
  storeLogLine("before year change", newYear - 1);
  storeLogLine("after year change", newYear);
  readLogBatch(true, 0, batch);
  assert(!strcmp(batch.entries[0], "31.12 23:59:59  before year change"));
  assert(!strcmp(batch.entries[1], "01.01 00:00:00  after year change"));
  storeLogLine("unsynchronized", 30); // Thirty seconds after boot, before NTP.
  readLogBatch(true, 0, batch);
  assert(!strcmp(batch.entries[2], "--.-- --:--:--  unsynchronized"));
  std::string longMessage(MAX_LOG_ENTRY * 2, 'x');
  addLogBuffer(longMessage.c_str());
  readLogBatch(true, 0, batch);
  assert(strlen(batch.entries[3] + LOG_PREFIX_LENGTH) == LOG_TEXT_SIZE - 1);

  clearLogBuffer();
  captureLogFragment("E (123) wifi:", 1, newYear);
  captureLogFragment("sta is connecting, cannot set config", 1, newYear);
  assert(logData.count == 0);
  captureLogFragment("\n", 1, newYear);
  readLogBatch(true, 0, batch);
  assert(batch.count == 1);
  assert(strcmp(batch.entries[0], "01.01 00:00:00  E  wifi:sta is connecting, cannot set config") == 0);
  captureLogFragment("\r\n  \t\n\033[0m\n", 1, newYear);
  assert(logData.count == 1); // no empty/whitespace/ANSI-only rows
  captureLogFragment("\033[0;31mI (456) MQTT: retry (backoff level 1)\033[0m\n", 1, newYear);
  assert(strstr(logData.buffer[1].text, "I  MQTT: retry (backoff level 1)"));
  captureLogFragment("plain (123) text\nI (oops) TAG: unchanged\n", 1, newYear);
  assert(strstr(logData.buffer[2].text, "plain (123) text"));
  assert(strstr(logData.buffer[3].text, "I (oops) TAG: unchanged"));
  captureLogFragment("I (1) A: ", 1, newYear);
  captureLogFragment("W (2) B: ", 2, newYear);
  captureLogFragment("second\n", 2, newYear);
  captureLogFragment("first\n", 1, newYear);
  assert(strstr(logData.buffer[4].text, "W  B: second"));
  assert(strstr(logData.buffer[5].text, "I  A: first"));
  captureLogFragment("discard on clear", 1, newYear);
  clearLogBuffer(); captureLogFragment("fresh\n", 1, newYear);
  assert(strcmp(logData.buffer[0].text, "fresh") == 0);
  clearLogBuffer();
  for (unsigned task = 1; task <= 5; ++task) {
    char text[8]; snprintf(text, sizeof(text), "task%u", task);
    captureLogFragment(text, task, newYear);
  }
  assert(logData.count == 1 && strcmp(logData.buffer[0].text, "task1") == 0);
  for (unsigned task = 2; task <= 5; ++task) captureLogFragment("\n", task, newYear);
  assert(logData.count == 5);
  clearLogBuffer();
  auto log = [](const char *format, ...) {
    va_list args; va_start(args, format);
    int result = custom_vprintf(format, args);
    va_end(args); return result;
  };
  std::string oversized(MAX_LOG_ENTRY * 2, 'x');
  assert(log("%s\n", oversized.c_str()) == static_cast<int>(oversized.size() + 1));
  log("I (%d) TAG: next (%s)\n", 99, "keep");
  assert(logData.count == 2);
  assert(strlen(logData.buffer[0].text) == LOG_TEXT_SIZE - 1);
  assert(!strcmp(logData.buffer[1].text, "I  TAG: next (keep)"));
  log("partial"); setLogRecording(false);
  log("ignored\n"); addLogBuffer("ignored");
  assert(logData.count == 2);
  setLogRecording(true); log("resumed\n");
  assert(logData.count == 3 && !strcmp(logData.buffer[2].text, "resumed"));
  clearLogBuffer(); telnet.lines.clear(); readLogger();
  assert(telnet.lines.size() == 1 && telnet.lines[0] == "log empty");
  puts("PASS: compact 200-entry logger, bounded batches, Telnet markers, overwrite, clear, time, fragments and callback.");
}
'''.replace('HEADER', header).replace('PENDING', pending).replace(
    'FUNCTIONS', '\n'.join(function(name) for name in (
        'logTimestamp', 'storeLogLine', 'setLogRecording', 'captureLogFragment',
        'custom_vprintf', 'clearLogBuffer', 'logRevision', 'readLogBatch', 'addLogBuffer'))
).replace('TELNET_READER', function('readLogger', telnet_source))
code = code.replace('nullptr', '0')
with tempfile.TemporaryDirectory(prefix='jarolift-logger-') as directory:
    cpp = Path(directory) / 'test.cpp'
    binary = Path(directory) / 'test'
    cpp.write_text(code)
    subprocess.run(['c++', '-std=c++17', '-fsanitize=address,undefined',
                    str(cpp), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
