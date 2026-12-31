"""Exercise the actual bounded logger reader without ESP or network access."""
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / 'src/message.cpp').read_text()
header = (ROOT / 'include/message.h').read_text().replace('#include <Arduino.h>', '#include <cstdint>').replace('#pragma once', '')


def function(name):
    start = re.search(r'^(?:static )?(?:void|uint32_t|int) ' + name + r'\(', source, re.M).start()
    start = source.rfind('\n', 0, start) + 1
    end = source.index('{', start) + 1
    depth = 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


code = r'''
#include <cassert>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <cctype>
#include <cstdarg>
#include <string>
HEADER
using TaskHandle_t = unsigned;
PENDING
TaskHandle_t currentTask = 1;
TaskHandle_t xTaskGetCurrentTaskHandle() { return currentTask; }
struct { bool serialStream = false; } telnetIF;
struct { void printf(const char *, ...) {} } telnet;
void telnetShell() {}
s_logdata logData{};
int logMux;
#define portENTER_CRITICAL(x) ((void)0)
#define portEXIT_CRITICAL(x) ((void)0)
namespace EspStrUtil { const char *getDateTimeString() { return "time"; } }
FUNCTIONS
int main() {
  clearLogBuffer();
  LogBatch batch;
  readLogBatch(true, 0, batch);
  assert(batch.reset && !batch.more && batch.count == 0);
  uint32_t first = batch.cursor;
  addLogBuffer("");
  assert(logRevision() == first);
  for (int i = 0; i < MAX_LOG_LINES; ++i) {
    char text[16]; snprintf(text, sizeof(text), "%03d", i); addLogBuffer(text);
  }
  assert(logData.lastLine == 0 && logData.count == MAX_LOG_LINES);
  uint32_t cursor = first;
  unsigned received = 0;
  do {
    readLogBatch(received == 0, cursor, batch);
    assert(batch.reset == (received == 0));
    assert(batch.count <= LOG_BATCH_LINES);
    for (unsigned i = 0; i < batch.count; ++i) {
      char expected[32]; snprintf(expected, sizeof(expected), "[time]  %03u", received++);
      assert(strcmp(batch.entries[i], expected) == 0);
    }
    cursor = batch.cursor;
  } while (batch.more);
  assert(received == MAX_LOG_LINES && cursor == logRevision());
  readLogBatch(false, cursor, batch);
  assert(!batch.reset && !batch.more && batch.count == 0);
  addLogBuffer("next");
  readLogBatch(false, cursor, batch);
  assert(!batch.reset && batch.count == 1 && strcmp(batch.entries[0], "[time]  next") == 0);
  // An independent browser still receives a full chronological buffer.
  readLogBatch(true, 0, batch);
  assert(batch.reset && strcmp(batch.entries[0], "[time]  001") == 0);
  readLogBatch(false, first, batch);
  assert(batch.reset && batch.more); // stale cursor after ring overwrite
  cursor = logRevision();
  clearLogBuffer();
  readLogBatch(false, cursor, batch);
  assert(batch.reset && batch.count == 0 && !batch.more);
  cursor = batch.cursor;
  addLogBuffer("after clear");
  readLogBatch(false, cursor, batch);
  assert(!batch.reset && batch.count == 1);
  // Unsigned revision wrap is safe for retained cursors.
  clearLogBuffer(); logData.revision = UINT32_MAX;
  cursor = logRevision(); addLogBuffer("wrapped");
  readLogBatch(false, cursor, batch);
  assert(!batch.reset && batch.cursor == 0 && batch.count == 1);
  addLogBuffer("second");
  readLogBatch(false, cursor, batch);
  assert(!batch.reset && batch.cursor == 1 && batch.count == 2);
  char longMessage[MAX_LOG_ENTRY * 2]; memset(longMessage, 'x', sizeof(longMessage)-1);
  longMessage[sizeof(longMessage)-1] = 0;
  addLogBuffer(longMessage);
  readLogBatch(false, 1, batch);
  assert(batch.count == 1 && strlen(batch.entries[0]) == MAX_LOG_ENTRY-1);
  clearLogBuffer();
  captureLogFragment("E (123) wifi:", 1, "time");
  captureLogFragment("sta is connecting, cannot set config", 1, "time");
  assert(logData.count == 0);
  captureLogFragment("\n", 1, "time");
  readLogBatch(true, 0, batch);
  assert(batch.count == 1);
  assert(strcmp(batch.entries[0], "[time]  E  wifi:sta is connecting, cannot set config") == 0);
  captureLogFragment("\r\n  \t\n\033[0m\n", 1, "time");
  assert(logData.count == 1); // no empty/whitespace/ANSI-only rows
  captureLogFragment("\033[0;31mI (456) MQTT: retry (backoff level 1)\033[0m\n", 1, "time");
  assert(strstr(logData.buffer[1], "I  MQTT: retry (backoff level 1)"));
  captureLogFragment("plain (123) text\nI (oops) TAG: unchanged\n", 1, "time");
  assert(strstr(logData.buffer[2], "plain (123) text"));
  assert(strstr(logData.buffer[3], "I (oops) TAG: unchanged"));
  captureLogFragment("I (1) A: ", 1, "time");
  captureLogFragment("W (2) B: ", 2, "time");
  captureLogFragment("second\n", 2, "time");
  captureLogFragment("first\n", 1, "time");
  assert(strstr(logData.buffer[4], "W  B: second"));
  assert(strstr(logData.buffer[5], "I  A: first"));
  captureLogFragment("discard on clear", 1, "time");
  clearLogBuffer();
  captureLogFragment("fresh\n", 1, "time");
  assert(strcmp(logData.buffer[0], "[time]  fresh") == 0);
  clearLogBuffer();
  for (unsigned task = 1; task <= 5; ++task) {
    char text[8]; snprintf(text, sizeof(text), "task%u", task);
    captureLogFragment(text, task, "time");
  }
  assert(logData.count == 1); // bounded fallback retains the evicted partial line
  assert(strcmp(logData.buffer[0], "[time]  task1") == 0);
  for (unsigned task = 2; task <= 5; ++task) captureLogFragment("\n", task, "time");
  assert(logData.count == 5);
  clearLogBuffer();
  // Exercise actual variadic callback, including a truncated newline.
  auto log = [](const char *format, ...) {
    va_list args; va_start(args, format);
    int result = custom_vprintf(format, args);
    va_end(args); return result;
  };
  std::string oversized(MAX_LOG_ENTRY * 2, 'x');
  assert(log("%s\n", oversized.c_str()) == static_cast<int>(oversized.size() + 1));
  log("I (%d) TAG: next (%s)\n", 99, "keep");
  assert(logData.count == 2);
  assert(strlen(logData.buffer[0]) == MAX_LOG_ENTRY - 1);
  assert(strcmp(logData.buffer[1], "[time]  I  TAG: next (keep)") == 0);
  log("partial");
  setLogRecording(false);
  log("ignored\n");
  addLogBuffer("ignored");
  assert(logData.count == 2);
  setLogRecording(true);
  log("resumed\n");
  assert(logData.count == 3 && !strcmp(logData.buffer[2], "[time]  resumed"));
  puts("PASS: actual logger buffer, all 200 rows, bounded batches, independent cursors, overwrite, clear and revision wrap.");
  puts("PASS: fragmented/colored logs, empty rows, timestamps, parentheses, concurrent tasks, bounded overflow and truncation.");
}
'''.replace('HEADER', header).replace('PENDING', source[
    source.index('struct PendingLogLine {'):source.index('esp_log_level_t logLevel')]
).replace('FUNCTIONS', '\n'.join(function(name) for name in (
    'setLogRecording', 'storeLogLine', 'captureLogFragment', 'custom_vprintf',
    'clearLogBuffer', 'logRevision', 'readLogBatch', 'addLogBuffer'))).replace('nullptr', '0')
with tempfile.TemporaryDirectory(prefix='jarolift-logger-') as directory:
    cpp = Path(directory) / 'test.cpp'
    cpp.write_text(code)
    binary = Path(directory) / 'test'
    subprocess.run(['c++', '-std=c++17', '-fsanitize=address,undefined', str(cpp), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
