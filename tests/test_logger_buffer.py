"""Exercise the actual bounded logger reader without ESP or network access."""
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / 'src/message.cpp').read_text()
header = (ROOT / 'include/message.h').read_text().replace('#include <Arduino.h>', '#include <cstdint>').replace('#pragma once', '')


def function(name):
    start = re.search(r'^(?:void|uint32_t) ' + name + r'\(', source, re.M).start()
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
HEADER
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
  puts("PASS: actual logger buffer, all 200 rows, bounded batches, independent cursors, overwrite, clear and revision wrap.");
}
'''.replace('HEADER', header).replace('FUNCTIONS', '\n'.join(function(name) for name in (
    'clearLogBuffer', 'logRevision', 'readLogBatch', 'addLogBuffer')))
with tempfile.TemporaryDirectory(prefix='jarolift-logger-') as directory:
    cpp = Path(directory) / 'test.cpp'
    cpp.write_text(code)
    binary = Path(directory) / 'test'
    subprocess.run(['c++', '-std=c++17', '-fsanitize=address,undefined', str(cpp), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
