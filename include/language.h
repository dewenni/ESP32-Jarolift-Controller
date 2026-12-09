#pragma once
#include <config.h>

#define MAX_LANG 2 // increase if you add more languages

constexpr int clampLanguageIndex(long index) {
  return index < 0 ? 0 : (index >= MAX_LANG ? MAX_LANG - 1 : static_cast<int>(index));
}

#ifndef MYLOG_LEVEL
#define MYLOG_LEVEL = ESP_LOG_INFO
#endif

namespace LANG {
constexpr const char *CODE[] = {"de", "en"};
};

// ======================================================================================
// mqtt messages : texts that are used for mqtt messages
// ======================================================================================
namespace WEB_TXT {
constexpr const char *ON[] = {"EIN", "ON"};
constexpr const char *OFF[] = {"AUS", "OFF"};
constexpr const char *OK[] = {"OK", "OK"};
constexpr const char *ERROR[] = {"FEHLER", "ERROR"};
constexpr const char *ACTIVE[] = {"aktiv", "active"};
constexpr const char *INACTIVE[] = {"inaktiv", "inactive"};
constexpr const char *FULL_DUPLEX[] = {"Vollduplex", "Full-Duplex"};
constexpr const char *CONNECTED[] = {"verbunden", "connected"};
constexpr const char *CONNECTING[] = {"Verbinde...", "Connecting..."};
constexpr const char *NOT_CONNECTED[] = {"nicht verbunden", "not connected"};
constexpr const char *CC1101_NOT_FOUND[] = {"Fehler: CC1101 Modul ist nicht verbunden!", "Error: CC1101 Modul not connected!"};
constexpr const char *JARO_KEYS_INVALID[] = {"Fehler: Jarolift Keys ungültig!", "Error: Jarolift keys invalid!"};
constexpr const char *SERIAL_INVALID[] = {"Die Basisseriennummer benötigt 1 bis 6 Hex-Ziffern.",
                                          "The base serial requires 1 to 6 hex digits."};
constexpr const char *SETUP_MODE_NO_RADIO[] = {"Setup-Mode: Funk ist aus. Netzwerk speichern und neu starten, dann steuern.",
                                               "Setup mode: radio is off. Save the network settings and restart to control shutters."};
constexpr const char *SHUTTER_CMD_UP[] = {"Rolladen AUF", "Shutter UP"};
constexpr const char *SHUTTER_CMD_DOWN[] = {"Rolladen ZU", "Shutter DOWN"};
constexpr const char *SHUTTER_CMD_STOP[] = {"Rolladen STOP", "Shutter STOP"};
constexpr const char *SHUTTER_CMD_SHADE[] = {"Rolladen SCHATTEN", "Shutter SHADE"};
constexpr const char *GROUP_CMD_UP[] = {"Gruppe AUF", "Group UP"};
constexpr const char *GROUP_CMD_DOWN[] = {"Gruppe ZU", "Group DOWN"};
constexpr const char *GROUP_CMD_STOP[] = {"Gruppe STOP", "Group STOP"};
constexpr const char *GROUP_CMD_SHADE[] = {"Gruppe SCHATTEN", "Group SHADE"};
constexpr const char *CMD_SET_SHADE[] = {"Kommando setze Schatten", "Command set shade"};
constexpr const char *CMD_LEARN[] = {"Kommando anlernen", "Command learn"};
constexpr const char *CMD_UNLEARN[] = {"Kommando ablernen", "Command unlearn"};
constexpr const char *CMD_SET_ENDPOINT_UP[] = {"setze Endlage oben", "set upper end point"};
constexpr const char *CMD_DEL_ENDPOINT_UP[] = {"lösche Endlage oben", "delete upper end point"};
constexpr const char *CMD_SET_ENDPOINT_DOWN[] = {"setze Endlage unten", "set lower end point"};
constexpr const char *CMD_DEL_ENDPOINT_DOWN[] = {"lösche Endlage unten", "delete lower end point"};
}; // namespace WEB_TXT

// ======================================================================================
// mqtt commands : texts that are used as topics for commands
// ======================================================================================
namespace MQTT_TOPIC {
constexpr const char *CMD_RESTART = {"/cmd/restart"};
constexpr const char *CMD_SHUTTER = {"/cmd/shutter"};
constexpr const char *STAT_SHUTTER = {"/status/shutter"};

}; // namespace MQTT_TOPIC

// ======================================================================================
// mqtt messages : texts that are used for mqtt messages
// ======================================================================================
namespace MQTT_MSG {
constexpr const char *DATETIME_CHANGED = {"date and time set to"};

}; // namespace MQTT_MSG
