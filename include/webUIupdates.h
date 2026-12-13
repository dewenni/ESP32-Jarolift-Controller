#pragma once
#include <stdint.h>

/* I N C L U D E S ****************************************************/

// time structure for burner runtime
struct timeComponents {
  int years;
  int days;
  int hours;
  int minutes;
};

/* P R O T O T Y P E S ********************************************************/
void updateAllElements();
void webUIupdates();
void updateGpioSettings();
void requestGitHubVersion();
void requestGitHubUpdate();
void webReadLogBatch(uint32_t clientId, const char *value);
