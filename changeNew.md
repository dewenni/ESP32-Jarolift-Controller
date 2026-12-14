# v2.2.0

## Deutsch

- **Funkbefehle pro Rollladen.** Bei automatischen Zielanfahrten sendet der Controller Start- und STOP-Befehle mit der angelernten Seriennummer des jeweiligen Kanals. Die Fahrzeit beginnt mit dessen erstem erfolgreich gesendeten Telegramm. Fällige STOP-Befehle haben Vorrang. Motorfahrten können sich weiterhin überlappen. [PR #97](https://github.com/dewenni/ESP32-Jarolift-Controller/pull/97)
- **Fahrtrichtung in MQTT und Home Assistant.** Der Rollladenstatus meldet bei bekannter Fahrtrichtung `opening` oder `closing`. Die Home-Assistant-Discovery wertet diese Zustände aus. Prozentwerte bleiben zeitbasierte Schätzungen. MQTT-Automatisierungen sollten die neuen Zustände berücksichtigen. [PR #99](https://github.com/dewenni/ESP32-Jarolift-Controller/pull/99)
- **GPIO-Preset und Status-LED.** Unter **Einstellungen → Gerät → GPIO-Zuweisung** liegen die Anschlüsse für CC1101, W5500 und Status-LED. Für das **RF-Gateway-433 v0.0.1 (ESP32-S3)** gibt es ein Platinen-Preset. Die optionale zweifarbige LED zeigt Betriebsbereitschaft und Setup-Modus. Änderungen werden nach dem Speichern und einem Neustart wirksam. Die serielle Diagnose auf dem ESP32-S3 läuft über USB-CDC. [Platinenvorstellung](https://github.com/dewenni/ESP32-Jarolift-Controller/discussions/100)
- **Konfigurationsbackup.** Unter **Tools → Konfiguration** lässt sich die gespeicherte Konfiguration zusätzlich direkt auf dem Gerät sichern, wiederherstellen und als Backup-Datei exportieren.
- **Live-Logger und Absturzdiagnose.** Neue Logzeilen erscheinen automatisch in der WebUI. Zusammengehörige Logfragmente werden korrekt dargestellt und WLAN-Wiederverbindungsversuche erzeugen weniger Wiederholungen im Log. Gespeicherte Absturzberichte lassen sich unter **Einstellungen → Zugriff & Wartung** mit dem Service-Passwort abrufen. Zu jeder Firmware-Variante gehört ein passendes ELF-Debugarchiv. [Anleitung zur Absturzdiagnose](https://github.com/dewenni/ESP32-Jarolift-Controller/blob/v2.2.0/Doc/Absturzdiagnose.md)
- **Sonnenaufgangs- und Sonnenuntergangstimer.** Mindest- und Höchstzeiten begrenzen die berechnete Auslösezeit jetzt minutengenau, auch bei gesetztem Zeitversatz. [PR #96](https://github.com/dewenni/ESP32-Jarolift-Controller/pull/96)

### Hinweise zum Update

Vor dem Update die Konfiguration auf den Computer exportieren. Firmware-Dateien gibt es für **ESP32, ESP32-S3 und ESP32-C3**. Die Builds für ESP32-S2 entfallen ab diesem Release. Bei einer neuen Konfiguration ist die WebUI-Anmeldung im Normalbetrieb standardmäßig deaktiviert. Die Anmeldeeinstellung wird beim Laden einer bestehenden Konfiguration übernommen.

## English

- **Per-shutter radio commands.** During automatic positioning, the controller sends start and STOP commands using each channel’s paired serial number. Travel timing starts with that channel’s first successfully transmitted telegram. Due STOP commands take priority. Shutter movements can still overlap. [PR #97](https://github.com/dewenni/ESP32-Jarolift-Controller/pull/97)
- **Movement direction in MQTT and Home Assistant.** Shutter status reports `opening` or `closing` when the direction is known. Home Assistant discovery uses these states. Percentage positions are still time-based estimates. Update MQTT automations that need to handle the new states. [PR #99](https://github.com/dewenni/ESP32-Jarolift-Controller/pull/99)
- **GPIO preset and status LED.** **Settings → Device → GPIO assignment** brings together the CC1101, W5500 and status LED pins. A board preset is available for the **RF-Gateway-433 v0.0.1 (ESP32-S3)**. The optional two-colour LED indicates operating readiness and setup mode. Changes take effect after saving and restarting. Serial diagnostics on ESP32-S3 use USB CDC. [Board introduction](https://github.com/dewenni/ESP32-Jarolift-Controller/discussions/100)
- **Configuration backup.** Under **Tools → Configuration**, you can back up the saved configuration on the device, restore it and export the backup file.
- **Live logger and crash diagnostics.** New log entries appear automatically in the WebUI. Related log fragments are displayed together, and Wi-Fi reconnect attempts generate fewer repeated messages. Saved crash reports are available with the service password under **Settings → Access & maintenance**. Each firmware variant comes with its matching ELF debug archive. [Crash diagnostics guide (German)](https://github.com/dewenni/ESP32-Jarolift-Controller/blob/v2.2.0/Doc/Absturzdiagnose.md)
- **Sunrise and sunset timers.** Minimum and maximum limits now clamp the calculated trigger time to the exact minute, including when an offset is configured. [PR #96](https://github.com/dewenni/ESP32-Jarolift-Controller/pull/96)

### Upgrade notes

Export the configuration to your computer before updating. Firmware files are available for **ESP32, ESP32-S3 and ESP32-C3**. This release drops ESP32-S2 builds. New configurations default to WebUI authentication disabled in normal operation. Existing configurations load their saved authentication setting.
