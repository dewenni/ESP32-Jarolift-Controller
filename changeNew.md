# v2.3.0

## Deutsch

- **Funkdiagnose** Unter **Diagnose → Funkdiagnose** kannst du prüfen, ob der Controller deine Fernbedienung empfängt, auch ohne vorherige Zuordnung. Du siehst Seriennummer, Taste, Bitmaske, Impulsverlauf und, sofern messbar, die Empfangsstärke in dBm. Der Empfang bestätigt keine Motorbewegung.
- **Empfangslog** Der Browser hält bis zu 128 Einträge und fasst Wiederholungen zusammen. Wähle eine Zeile aus, um den Impulsverlauf zu prüfen. Du kannst das Log als Text kopieren oder mit Pulszeiten als JSON speichern. Die Aufzeichnung endet nach zwei Minuten oder beim Verlassen der Funkdiagnose.
- **Diagnose und Service** Systemlog, Funkdiagnose und Absturzdiagnose haben eigene Reiter. Wähle im Systemlog unter **Loglevel** die Option **Aus**, um die Aufzeichnung zu pausieren. Die bisherigen Einträge bleiben erhalten. Kalibrierung und Zuordnung der Fernbedienungen findest du weiterhin unter **Service**.
- **Wartung** Die bisherige Seite **Tools** heißt jetzt **Wartung**. Hier kannst du die Firmware lokal oder über GitHub aktualisieren, die Konfiguration sichern und wiederherstellen und den ESP neu starten. Ein Klick auf die Versionsnummer öffnet die Versionshinweise.
- **Lokale Firmware-Updates** Der Controller erkennt auch dann Fortschritt, wenn sich die Prozentanzeige noch nicht ändert. Bei einem Abbruch verarbeitet er wiederholte Fehlermeldungen nur einmal. Das verhindert wiederholte Watchdog-Warnungen. Ein Update gilt erst als erfolgreich, wenn die neue Startpartition ausgewählt ist.

### Hinweise zum Update

Exportiere vor dem Update die Konfiguration auf deinen Computer. Wähle die OTA-Datei für deinen Chip (ESP32, ESP32-S3 oder ESP32-C3). Wenn du die Funkdiagnose mit einer angelernten Fernbedienung testest, kann sich der Rollladen bewegen.

## English

- **Radio diagnostics** Open **Diagnostics → Radio diagnostics** to check whether the controller receives your remote, even if you have not mapped it yet. The view shows the serial number, button, bitmask and pulse trace. Signal strength appears in dBm when available. Reception does not confirm motor movement.
- **Reception log** The browser keeps up to 128 entries and groups repeated frames. Select a row to inspect its pulse trace. Copy the log as text or save it as JSON with pulse timings. Recording stops after two minutes or when you leave radio diagnostics.
- **Diagnostics and service** System log, radio diagnostics and crash diagnostics each have their own tab. Set the log level to **Off** to pause system logging while keeping existing entries. Calibration and remote mappings remain under **Service**.
- **Maintenance** The **Tools** page is now called **Maintenance**. Use it to update the firmware from a local file or GitHub, back up and restore your configuration, or restart the ESP. Select the version number to read the release notes.
- **Local firmware updates** The controller detects progress even when the displayed percentage stays the same. It handles repeated errors only once per failed upload to prevent repeated watchdog warnings. It reports success only after the new boot partition has been selected.

### Upgrade notes

Export the configuration to your computer before updating. Select the OTA file for your chip (ESP32, ESP32-S3 or ESP32-C3). Testing radio reception with a paired remote can move the shutter.
