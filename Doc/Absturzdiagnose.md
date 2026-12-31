# Absturzdiagnose

Unter **Diagnose → Absturzdiagnose** zeigt Jarolift an, ob ein Core-Dump gespeichert ist. Der Neustartgrund steht unter **System**. Ein manueller Neustart ist unter **Wartung** erreichbar.
Details, Download und Löschen erfordern das eingerichtete Service-Passwort und den
Normalbetrieb. Der Download erhält den Bericht auf dem Gerät. Ein Neustart erhält
ihn ebenfalls, ein weiterer Absturz kann ihn überschreiben. Ein Core-Dump enthält
Task-Stacks und Register und kann Zugangsdaten enthalten.

Die aktuelle Partitionstabelle enthält auf ESP32, ESP32-S3 und ESP32-C3 eine
64-KiB-Core-Dump-Partition. Bei einer älteren Installation zählt die tatsächlich
geflashte Partitionstabelle. Ein OTA-Update tauscht sie nicht aus. Auf dem
ESP32-C3 wertet das Host-Werkzeug den Backtrace aus dem heruntergeladenen Dump aus.

## Dump auswerten

Der Build erzeugt pro Chip `release/<Chip>_jarolift_debug_<Version>.zip` mit
`firmware.elf` und `build-info.json`. GitHub-Releases enthalten diese Archive
zusammen mit den Binaries. Bei lokalen Builds das Archiv vor dem nächsten Build
derselben Version sichern.

Den im Bericht angezeigten ELF-Hash mit dem Anfang von `elf_sha256` in
`build-info.json` vergleichen. Mit dem zur ESP-IDF-Version passenden
`esp-coredump` und der entpackten ELF-Datei lässt sich der Dump auswerten.

```sh
esp-coredump info_corefile -t raw -c jarolift-coredump-<Hash>.bin firmware.elf
```
