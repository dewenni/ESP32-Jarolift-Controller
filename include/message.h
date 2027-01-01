#pragma once
#include <Arduino.h>

/* D E C L A R A T I O N S ****************************************************/

#define MAX_LOG_LINES 200
#define MAX_LOG_ENTRY 128 // scratch space for incoming system log fragments

// Preserve the original 102 bytes of message text plus the terminator.
constexpr size_t LOG_TEXT_SIZE = 103;
constexpr size_t LOG_PREFIX_LENGTH = sizeof("DD.MM HH:MM:SS  ") - 1;
struct LogEntry {
  uint32_t timestamp;
  char text[LOG_TEXT_SIZE];
};
static_assert(sizeof(LogEntry) <= 108, "Check RAM budget for the system log buffer");

struct s_logdata {
  int lastLine;
  uint16_t count;
  uint32_t revision;
  LogEntry buffer[MAX_LOG_LINES];
};

extern s_logdata logData;

/* P R O T O T Y P E S ********************************************************/
void messageSetup();
void messageCyclic();
void addLogBuffer(const char *message);
void clearLogBuffer();
void setLogRecording(bool enabled);
// Small, chronological copies; never send WebSocket data from the log callback.
constexpr uint8_t LOG_BATCH_LINES = 8;
struct LogBatch {
  char entries[LOG_BATCH_LINES][LOG_PREFIX_LENGTH + LOG_TEXT_SIZE];
  uint32_t cursor;
  uint8_t count;
  bool reset;
  bool more;
};
uint32_t logRevision();
void readLogBatch(bool full, uint32_t cursor, LogBatch &batch);
void setLogLevel(uint8_t level);
