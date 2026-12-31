#pragma once
#include <Arduino.h>

/* D E C L A R A T I O N S ****************************************************/

#define MAX_LOG_LINES 200
#define MAX_LOG_ENTRY 128 // max length of one entry

struct s_logdata {
  int lastLine;
  uint16_t count;
  uint32_t revision;
  char buffer[MAX_LOG_LINES][MAX_LOG_ENTRY];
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
  char entries[LOG_BATCH_LINES][MAX_LOG_ENTRY];
  uint32_t cursor;
  uint8_t count;
  bool reset;
  bool more;
};
uint32_t logRevision();
void readLogBatch(bool full, uint32_t cursor, LogBatch &batch);
void setLogLevel(uint8_t level);
