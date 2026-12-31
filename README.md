<div align="center">
<img style="width: 100px;" src="./Doc/ESP32_Jarolift_Controller_Logo.svg">

<h3 style="text-align: center;">ESP32-Jarolift-Controller</h3>
</div>

-----

**[🇩🇪 Deutsche Version der Beschreibung](README_DE.md)**

-----

<div align="center">

[![Current Release](https://img.shields.io/github/release/dewenni/ESP32-Jarolift-Controller.svg)](https://github.com/dewenni/ESP32-Jarolift-Controller/releases/latest)
![GitHub Release Date](https://img.shields.io/github/release-date/dewenni/ESP32-Jarolift-Controller)
![GitHub last commit](https://img.shields.io/github/last-commit/dewenni/ESP32-Jarolift-Controller)
![GitHub Downloads (all assets, all releases)](https://img.shields.io/github/downloads/dewenni/ESP32-Jarolift-Controller/total?label=downloads%20total&color=%23f0cc59)
![GitHub Downloads (all assets, latest release)](https://img.shields.io/github/downloads/dewenni/ESP32-Jarolift-Controller/latest/total?label=downloads%20latest%20Release&color=%23f0cc59)

![GitHub watchers](https://img.shields.io/github/watchers/dewenni/ESP32-Jarolift-Controller?style=social)
[![GitHub stars](https://img.shields.io/github/stars/dewenni/ESP32-Jarolift-Controller.svg?style=social&label=Star)](https://github.com/dewenni/ESP32-Jarolift-Controller/stargazers/)

</div>

<div align="center">

[![Support this project on GitHub Sponsors](Doc/github-sponsors.png)](https://github.com/sponsors/dewenni)

I develop and maintain this project in my spare time. If you find it useful, consider supporting my work through [GitHub Sponsors](https://github.com/sponsors/dewenni). Every contribution is greatly appreciated!

</div>

-----

# ESP32-Jarolift-Controller

Controlling Jarolift(TM) TDEF 433MHz radio shutters via **ESP32** and **CC1101** Transceiver Module in asynchronous mode.

<img src="./Doc/webUI_shutter.png" alt="Shutter controls" width="720">

## Features

- **Web-based User Interface (WebUI):**  
A modern, mobile-friendly interface for easy configuration and control.

- **MQTT Support:**  
Communication and control of devices are handled via MQTT, a lightweight and reliable messaging protocol.

- **HomeAssistant Integration:**  
Automatic device discovery in HomeAssistant through MQTT Auto Discovery for seamless integration.

- **Support for up to 16 Roller Shutters:**  
Control up to 16 roller shutters with ease, all managed through the WebUI and MQTT.

- **Support for up to 6 Roller Shutter Groups:**  
define shutter groups to control several shutters at once

- **Timer function**  
stand alone timer function with fixed time, sunrise or sunset as trigger.

- **Time-based percentage positioning:**
Optional percentage targets with optional referencing and per-shutter calibration. WebUI, MQTT and Home Assistant share the estimated opening: 0% closed, 100% open.

- **Original remote registration:**
Assign captured single channels to one or several shutters on the Service page. Received individual and group commands update the shared status.

### WebUI-Demo

For a first impression of the functions and the WebUI, a limited demo is also available.  
This can be accessed via the following link: [WebUI-DEMO](https://dewenni.github.io/ESP32-Jarolift-Controller/)

Experimental version.
Use at your own risk. For private/educational use only. (Keeloq algorithm licensed only to TI Microcontrollers)
This project is not affiliated in any way with the vendor of the Jarolift components.
Jarolift is a Trademark of Schöneberger Rolladenfabrik GmbH & Co. KG

This version is for an ESP32 and is based on ideas and code from [madmartin/Jarolift_MQTT](https://github.com/madmartin/Jarolift_MQTT).

### Project Homepage, Forum and Author

The original control code was written from Steffen Hille in Nov, 2017

The project home is here: [Project Home](http://www.bastelbudenbuben.de/2017/04/25/protokollanalyse-von-jarolift-tdef-motoren/)

-----

# Table of Contents

- [Hardware](#hardware)
  - [RF-Gateway-433](#rf-gateway-433)
  - [ESP32](#esp32)
  - [CC1101 433Mhz](#cc1101-433mhz)
  - [Optional: Ethernet Module W5500](#optional-ethernet-module-w5500)
- [Getting started](#getting-started)
  - [Platform-IO](#platform-io)
  - [ESP-Flash-Tool](#esp-flash-tool)
  - [OTA-Updates](#ota-updates)
  - [Setup-Mode](#setup-mode)
  - [Access and passwords](#access-and-passwords)
  - [Configuration](#configuration)
  - [Config Import and Export](#config-import-and-export)
    - [Base serial migration](#base-serial-migration)
  - [Teach-in of roller shutters](#teach-in-of-roller-shutters)
  - [Migration](#migration)
- [WebUI](#webui)
  - [Channels](#channels)
  - [Groups](#groups)
  - [Timer](#timer)
  - [Service](#service)
  - [Percentage positioning](#percentage-positioning)
  - [Original remote registration](#original-remote-registration)
- [MQTT](#mqtt)
  - [Commands](#commands)
  - [Status](#status)
  - [Home Assistant](#home-assistant)
- [Optional Communication](#optional-communication)
  - [System log and radio diagnostics](#system-log-and-radio-diagnostics)
  - [Telnet](#telnet)

-----

# Hardware

See [working setups](https://github.com/dewenni/ESP32-Jarolift-Controller/discussions/34) shared by other users.

## RF-Gateway-433

The [RF-Gateway-433](https://github.com/dewenni/ESP32-Jarolift-Controller/discussions/100) is a custom board for the Jarolift Controller. It combines an ESP32-S3 with Ethernet and a 433 MHz radio module.

<img src="./Doc/RF_Gateway_433_Case.png" alt="RF-Gateway-433 in its enclosure with an external antenna" width="48%"> <img src="./Doc/RF_Gateway_433_board.png" alt="RF-Gateway-433 board with Ethernet port and radio module" width="48%">

## ESP32

**Supported ESP32 variants (at least 4 MB flash)**

- `ESP32-WROOM-32 series` (e.g. WROOM, WROOM-32D, WROOM-32U)
- `ESP32-WROVER series` (e.g. WROVER, WROVER-B, WROVER-IE)
- `ESP32-MINI series`
- `ESP32-S3 series`
- `ESP32-C3 series`

**Unsupported**

- `ESP32-S2 series`
- `ESP32-H series`
- `YB-ESP32-S3-ETH`
- `WT32-ETH01`

Starting with firmware version **v2.2.0**, releases no longer include ESP32-S2 builds. Its limited internal RAM leaves too little headroom for reliable operation with the current feature set. For new builds, use an ESP32-S3 or ESP32-C3.

## CC1101 433Mhz

**compatible and tested products:**

- `EBYTE E07-M1101D-SMA V2.0`
- `CC1101 433MHZ Green`


a standard SPI GPIO configuration is:

| CC1101-Signal| ESP-GPIO|
|--------------|---------|
| VCC          | --      |
| GND          | --      |
| GD0          | 21      |
| GD2          | 22      |
| SCK/CLK      | 18      |
| MOSI         | 23      |
| MISO         | 19      |
| CS(N)        | 5       |

<img style="width: 500px;" src="./Doc/ESP32_CC1101_Steckplatine.png">

<img style="width: 500px;" src="./Doc/ESP32_CC1101_Schaltplan.png"> 

<img style="width: 500px;" src="./Doc/hw_1.png">

example with ESP32-Mini and CC1101

## Optional: Ethernet Module W5500

It is also possible to connect a W5500 Ethernet module to the Board or a generic ESP32.  

**compatible and tested products:**

- `W5500` HanRun (HR911105A)
- `W5500 Lite` HanRun (HR961160C)


> [!IMPORTANT]
> The connection cable should be as short as possible (approx 10cm)

Example for generic ESP32-Mini (Standard SPI port is used by CC1101)

| Signal| GPIO |
|-------|------|
| CLK   | 25   |
| MOSI  | 26   |
| MISO  | 27   |
| CS    | 32   |
| INT   | 33   |
| RST   | 17   |

-----

# Getting started

## Platform-IO

The software is created with [Visual Studio Code](https://code.visualstudio.com) and the [pioarduino-Plugin](https://github.com/pioarduino/pioarduino-vscode-ide).  
After installing the software you can clone the project from GitHub or you can download it as zip and open it in PlatformIO.
Then adapt the `upload_port` and corresponding settings in `platformio.ini` to your USB-to-serial Adapter and upload the code to the ESP.

> [!NOTE]
> Python must also be installed in order to fully compile the project. The scripts folder contains, for instance, scripts for creating the web pages that are called when the project is compiled.

## ESP-Flash-Tool

In the releases, you can find also the binary of the Software. If you don´t want to use PlatformIO, you can also use the `esp32_jarolift_controller_flash_vx.x.x.bin` file and flash it directly on the ESP. This bin-file is already a merge with bootloader.bin, partitions.bin and the application.bin. You can flash this image an the ESP at address 0x00.  

**Windows**  
There are several tools available to flash binaries to the ESP.  
One of them is [espressif-flash-download-tool](https://www.espressif.com/en/support/download/other-tools)

**macOS/Linux**  
for Mac it is hard to find a tool with a graphical UI, but you can simple use the esptool.py:

1. open Terminal
2. install esptool: `pip install esptool`  
3. optional get the install path: `which esptool.py`  
4. set path: `export PATH="$PATH:/<path>/esptool.py"` (<- change <path> with result from 3.)
5. goto path where the bin file is located
6. get Device String: `ls /dev/tty* | grep usb` (use this in next Step for <UPLOAD-PORT>)
7. upload: `esptool.py -p <UPLOAD-PORT> write_flash 0x00 esp32_jarolift_controller_flash_vx.x.x.bin`  

## OTA-Updates

### local Web OTA-Update

Open **Maintenance → Firmware update → Local file**, select the OTA binary for your ESP variant and click **Install file**. For an ESP32, the release file is named `esp32_jarolift_ota_vX.Y.Z.bin`; other chip variants have their own prefix. Use the OTA file, not the complete `*_flash_*` image used for initial installation. Upload progress and the result appear under Maintenance.

<img width="720" src="./Doc/webUI_local_ota_en.png" alt="Local update with simulated progress at 59%">

### GitHub OTA-Update

Open **Maintenance → Firmware update → From GitHub** and click **Check GitHub version**. The installed version, latest published release and availability of a matching OTA file are displayed directly on this page. A separate installation button appears when an installable release is found; checking alone does not start an update. Older releases are explicitly marked as a downgrade and require confirmation.

Select the version number to read the release notes. When you open the WebUI, your browser checks GitHub directly for the latest public release and caches the result locally for six hours. **Check again** refreshes it immediately. An amber dot appears only when a newer version is available. **Go to maintenance** opens Maintenance, where you can start the installation yourself.

<img width="720" src="./Doc/webUI_github_ota_en.png" alt="GitHub update with simulated progress at 73%">

### PlatformIO OTA-Update

Wireless uploads via ArduinoOTA use the **service password**, independently of WebUI authentication. Set it under **Settings → Access & security → Service access**. In normal operation, an empty service password disables ArduinoOTA; there is no default-password fallback.

In `platformio.ini`, use the appropriate environment and set:

```ini
upload_protocol = espota
upload_port = <ESP-IP-address>
upload_flags = --auth=<service-password>
```

ArduinoOTA does not require a username. In Setup Mode it uses the fixed password described under [Access and passwords](#access-and-passwords).

Interrupted browser uploads are aborted after 60 seconds without progress, restoring the previous watchdog state. The controller confirms new OTA firmware after 30 seconds of uptime, including when offline. Before confirmation, a reboot can trigger the bootloader rollback to the previous firmware.

Before updating to v2.0.2 (`config.version=8`), export your `config.json`. Keep the backup for a downgrade or OTA rollback. See [Base serial migration](#base-serial-migration).

## Setup Mode

Setup Mode provides access for initial configuration and recovery. It is activated when WiFi is enabled without an SSID, when both network interfaces are disabled, or when enabled WebUI authentication has incomplete credentials. A missing or unreadable configuration also enters recovery. It can also be requested by restarting the ESP **five times**, with each restart occurring within five seconds of the previous start.

The ESP creates the WiFi access point **`ESP32-Jarolift`**. Connect to it and open **<http://192.168.4.1>**. The access point itself has no WiFi password; the WebUI login is **`admin` / `jarolift-2026!`**. These are fixed Setup Mode credentials and also work with an empty or damaged `config.json`. Configured normal-operation credentials do not replace them.

Configure the network, save the settings and restart for normal operation.

## Access and passwords

WebUI access and service access are configured separately under **Settings → Access & security**:

| Access | Normal operation | Setup Mode |
| --- | --- | --- |
| WebUI | Optional authentication: freely chosen username and password, plus an enable switch. With authentication disabled, no login is required. | Authentication always enabled: username `admin`, password `jarolift-2026!`, independent of the configuration. |
| Local/GitHub update through the WebUI, configuration import/export | Follows WebUI authentication; no additional service password. | Uses the Setup Mode WebUI login. |
| Remote OTA through ArduinoOTA | Requires the separately configured service password. Disabled if it is empty. No username. | Fixed password `jarolift-2026!`; no username. |
| Telnet | Must be enabled separately and requires the service password. Disabled if the password is empty. No username. | Still requires the Telnet enable setting; when enabled, uses `jarolift-2026!`. Not enabled automatically by Setup Mode. |

Changing the WebUI password does not change the service password, and disabling WebUI authentication does not remove service-password protection. The service password is shared by Telnet and ArduinoOTA.

## Configuration

Settings are organised into five categories. Within a category, expand the section you want to edit.

| Category | Sections and purpose |
| --- | --- |
| **General** | Language, NTP server/time zone and geographic location. Latitude and longitude are used for sunrise/sunset timers. |
| **Network** | WiFi credentials, optional fixed access point (BSSID), IP configuration and Ethernet/W5500 configuration. GPIO assignment is under Device. |
| **Integrations** | MQTT broker/topic/credentials, Home Assistant discovery and homee. Home Assistant discovery requires MQTT to be configured and enabled. |
| **Device** | Global positioning switch, JAROLIFT protocol settings, shutters, groups and GPIO assignment including W5500, the board preset and status LED. Configure controller serial/master keys, device counter and learning method here; enable and name shutters, pair motors and define groups. |
| **Access & security** | Optional WebUI authentication and the separate service password with the Telnet enable switch. See [Access and passwords](#access-and-passwords). |

WiFi offers separate search buttons for **SSID** and **access point/BSSID**. Select a detected entry in the dialog or enter a hidden SSID manually. Leaving BSSID empty allows automatic access-point selection. A fixed BSSID binds the connection to that access point; changing the SSID clears the previous BSSID.

Positioning is enabled globally under **Device**, but each shutter must be calibrated separately on the **Service** page. Original remote associations are also managed on **Service**, next to the selected shutter; they are no longer entered manually in Settings.

Changes are saved automatically. **GPIO and JAROLIFT protocol changes require a restart.** German and English are available for the interface and language-dependent messages.

**Settings → Device → GPIO assignment** groups the CC1101, W5500 and status LED
pins. **Open GPIO assignment** under Network → Ethernet links to this section.
The **RF-Gateway-433 v0.0.1 (ESP32-S3)** preset applies the
[documented board pins](https://github.com/dewenni/RF-Gateway-433/blob/main/GPIO.md)
with **Apply pin assignment**, including green on GPIO10 and red on GPIO43.
It does not enable Ethernet or change network parameters, master keys, serial
numbers or counters. Pins remain editable; differing assignments are shown as
**Custom**. The preset is only available on ESP32-S3. GPIO and LED changes take
effect after saving and a manual restart.

The optional two-colour indication uses two discrete, active-high outputs:
green means ready, red means not ready, and alternating red/green means setup
mode. Readiness requires successful CC1101/transmitter initialization, configured
master keys, a valid serial number and an enabled network connection with an IP
address. MQTT must also be connected if enabled. The GPIO section shows the
reason when not ready. This does not confirm matching motor keys, radio range
or motor response. Older configurations retain the single-colour setup indicator;
`-1` disables an LED output. ROM output may briefly light the red LED at power-on.
The S3 build uses USB CDC for serial diagnostics, keeping UART0 GPIO43/44 free.

<img src="./Doc/webUI_settings.png" alt="WebUI settings" width="720">

## Config Import and Export

Under **Maintenance → Configuration**, view, export or import `config.json`. The selected import file may have any name; it is always stored as `config.json`. Valid JSON with the project's section is checked before replacement. The device restarts automatically after a successful import or restore.

**Backup on device** copies the already saved configuration to `config_backup.json`. Restoring replaces the current configuration and keeps the backup. Both files show their last save time, or “Time unknown” if no valid device time was available. Write or space errors preserve the previous destination file.

Use **Export backup** to download the saved snapshot as `config_backup.json` without restoring it first.

The local backup uses the same flash and does not replace exporting a copy to a computer. It contains credentials and covers configuration only, not separately stored counters or history. Treat exported files as private and do not publish them unredacted.

<img width="720" src="./Doc/webUI_maintenance_en.png" alt="Maintenance">

### Base serial migration

The base serial in the WebUI is the starting value for the radio serial the controller transmits. To form the 28-bit radio serial, the firmware shifts the six-digit hexadecimal base serial to the left and appends the channel index. Firmware v2.0.2 (`config.version=8`) reduces this internal shift from 8 to 4 bits. Four bits are enough for the 16 channel indices.

To compensate for the new shift, the firmware automatically converts the stored base serial once per configuration with `config.version<8`, both on update and when importing an older backup. For example, under **Settings → Device → JAROLIFT**, `012345` becomes `123450`. The first channel (index `0`) has the same radio serial `1234500` before and after the update.

The radio identity of all 16 channels is preserved for installations on v2.0.0 or v2.0.1 and for installations before v2.0.0 with a base serial of `0FFFFF` or less. Motors paired on these installations need no new teach-in.

If an installation predates v2.0.0 and used a base serial above `0FFFFF`, some motors may require a new teach-in because the old firmware could generate different keys or incorrect commands. The warning is based on the stored base serial alone, so it also appears when migrating a base serial above that limit from v2.0.0 or v2.0.1.

**Downgrade or OTA rollback.** If you return from v2.0.2 (`config.version=8`) to an older release, wait for the older firmware to start, restore the pre-update `config.json` and restart before operating the shutters. Keep the current transmitter device counter, which is stored separately in flash. For a planned downgrade, record the counter just before switching firmware and verify it after restoring the configuration.

## Teach-in of roller shutters

There are basically several ways to teach-in a roller shutter.
There are the same options as when using the original remote controls.

### Teach-in by pressing the teach-in button on the motor

Every TDEF motor has a button for programming new remote controls.
If you press this button, the motor confirms the learning process with a vibration.

> [!TIP]
> If you cannot reach the button, you can also switch the motor off for a few seconds. For example, by briefly switching off the fuse.

Now press the corresponding ‘Learn button’ in the WebUI in the settings for the respective roller shutter within 5 seconds.
If the roller shutter has been successfully programmed, the motor will vibrate again.

### Programming by copying an existing radio code

Alternatively, you can also use an already programmed remote control and ‘copy’ it.
To do this, press the UP and DOWN buttons simultaneously on the already programmed transmitter. Then, on this transmitter, press the STOP button
eight times on this transmitter. The motor will vibrate briefly to confirm.

Now press the corresponding ‘Learn button’ in the WebUI in the settings for the respective roller shutter within 5 seconds.
If the roller shutter has been successfully learnt, the motor will vibrate again.

## Migration

These instructions apply to ESP32 firmware v2.0.2 or later. To keep the existing motor pairings, transfer the transmitter settings from [madmartin/Jarolift_MQTT](https://github.com/madmartin/Jarolift_MQTT).

### Get a working Setup of this Project

If you update an existing ESP32 installation via OTA, wait for firmware confirmation before restarting. See [OTA-Updates](#ota-updates).

Set up the ESP32 with the GPIO assignments for its CC1101 wiring. Restart the ESP32 after any GPIO changes. Under **Settings → Device → JAROLIFT**, enter the same master keys as on the old controller.

### Get the right serial number

After updating, manually enter the base serial configured on the **old Jarolift_MQTT controller** under **Settings → Device → JAROLIFT** on the ESP32. Use up to six hex digits without `0x`, for example `12DEAF`. The automatic conversion on update preserves the radio serials already used by the ESP32. Transferring the Jarolift_MQTT radio identity requires this manual step. See [Base serial migration](#base-serial-migration).

If you cannot read the old base serial, send an individual UP command on **channel 0** from the old controller and read its full radio serial in **Diagnostics → System log**. Remove `0x` and the last hex digit (the `0` for channel 0), then adjust the leading zeros to get six hex digits. For a received serial of `0x012DEAF0`, enter `12DEAF` as the base serial.

### Get the right Device Counter

After the last command from the old controller, read its current device counter on its WebUI **System** page. Then switch off the old controller so only the ESP32 sends commands with that radio identity. Copy the exact counter value to **Settings → Device → JAROLIFT → Device Counter**.

### define the Shutter

Set up and enable the shutters in the same channel order. Old channel `0` corresponds to channel `1` in the ESP32 WebUI, up to old channel `15` on ESP32 channel `16`.

Restart the ESP32 and check in **Diagnostics → System log** that it loaded the transferred device counter from flash. Then test one previously paired shutter with an individual command. If it does not respond, verify the radio serial for that channel, the master keys and the transferred counter before proceeding.

-----

# WebUI

The WebUI is responsive and also offers a mobile layout.

Desktop version

<img src="./Doc/webUI_shutter.png" alt="Shutter controls" width="720">

Mobile version

<img src="./Doc/webUI_mobile_1.jpeg" alt="Mobile channel controls" width="30%"> <img src="./Doc/webUI_mobile_3.jpeg" alt="Mobile timer" width="30%"> <img src="./Doc/webUI_mobile_2.jpeg" alt="Mobile radio diagnostics" width="30%">

## Channels

Each enabled shutter has its own control with **UP, STOP, DOWN and SHADE**. These buttons remain available independently of percentage positioning.

With positioning disabled globally, the additional position section is hidden. With positioning enabled:

- **Not calibrated:** only a compact notice and a link to calibration appear below the normal buttons.
- **Calibrated:** a small shutter graphic and estimated opening are shown, together with a target slider and a separate execute button. Moving the slider selects a target; only pressing the execute button starts the movement.
- **Position unknown:** no measured position is implied. With referencing enabled, a percentage target can still be requested. Without referencing, first allow a full UP/DOWN run to complete.

<img src="./Doc/webUI_channels.png" alt="Channel controls with position setting" width="720">

## Groups

Configured groups offer the same UP/STOP/DOWN/SHADE commands for their selected shutters. Percentage targets for groups are not currently supported.

<img src="./Doc/webUI_groups.png" alt="Shutter groups" width="720">

## Timer

Timers control an individual shutter or a group of shutters. Choose a fixed time, sunrise or sunset, optionally with an offset, plus weekdays and the command. Geographic coordinates are configured under **Settings → General**. The shutter-selection dialog creates the target bitmask automatically.

<img src="./Doc/webUI_timer.png" alt="Timer settings" width="720">


## Service

Select the shutter at the top of the Service page. The same selection is used for manual operation, setting/deleting motor end positions, setting the shade position, position calibration and original-remote associations.

Motor pairing is configured under **Settings → Device → Shutters**. Registering an original remote on Service only tells the ESP about an existing motor/remote relationship; it does not pair the remote with the motor.

<img src="./Doc/webUI_service.png" alt="Service controls" width="720">

## Percentage positioning

### Principle and activation

The motors do not report their position or end stops. Positioning therefore uses **calibrated travel times**, not measured position feedback. The opening scale is **0% = fully closed, 100% = fully open**.

Enable the feature under **Settings → Device → Position control**. It is optional and applies globally; only individually calibrated shutters receive percentage controls. Other shutters remain usable with their normal buttons.

By default, every percentage request first travels to a known end position, regardless of the previously estimated position:

| Target opening | Movement |
| --- | --- |
| 0% | Fully close. |
| More than 0%, below 50% | Fully close, pause, then open to the requested percentage. |
| 50% to below 100% | Fully open, pause, then close to the requested percentage. |
| 100% | Fully open. |

The reference run uses the full calibrated travel time plus a reserve of 5%, at least one second and at most three seconds. The direction-change pause is 600 ms. This deliberately takes longer than a direct move, but avoids relying on a remembered starting position after unobserved remote operation.

Under **Settings → Device → Position control → Reference run before positioning**, referencing can be disabled when shutters are controlled exclusively through the ESP. Intermediate moves then use the known estimated position directly. After restart, STOP, SHADE or cancellation, first allow a full UP/DOWN run to complete; intermediate targets are rejected until then. 0/100% remain available. Intermediate moves retain the shared queue to protect STOP timing.

### Calibrating a shutter

First configure the motor's actual end stops. Calibration does not replace them. Mark the halfway point of the opening height and keep the shutter in direct view.

1. On **Service**, select the enabled shutter and close it completely with the normal buttons.
2. Open calibration and confirm the fully closed starting position.
3. Start opening. Confirm when the shutter curtain first lifts, when it reaches half height, and when it is fully open.
4. From the fully open position, start closing. Confirm half height, arrival of the bottom edge at the bottom, and finally complete slat closure.
5. Review and explicitly apply the recorded times. Only this replaces existing calibration and stores it in `config.json`.

These landmarks account for the initial take-up/slat movement and approximate the changing winding diameter using separate opening and closing curves with linear interpolation between the marks. The values are elapsed times from the start of each direction, not individual segment durations. Each direction is limited to 180 seconds; implausible timings are rejected.

Keep the calibration page in the foreground. The browser sends a heartbeat; after more than six seconds without it, the ESP aborts calibration and sends STOP. This requires the ESP to remain operational and the radio command to reach the motor. A connection loss does not guarantee an immediate stop.

<img style="width: 500px;" src="./Doc/webUI_calibration.gif">

### Status, manual operation and limitations

Calibration survives a restart; the current position estimate does not. STOP, SHADE and a restart make the position unknown. With calibrated shutters, manual UP/DOWN assumes the end position only after the full travel time plus reserve. Received commands from assigned original remotes update the same estimate, even without MQTT. Signals that are not received cannot be accounted for.

Up to **16 automatic target runs** can overlap. WebUI, MQTT and Home Assistant also share a RAM queue for up to **16 waiting targets**. New requests are collected for 200 ms. Each channel receives its own reference, target and STOP commands. Motor runs can overlap, while the radio sends one command at a time and reserves time for upcoming STOPs. A new target replaces the waiting target for the same shutter without changing its queue position. The WebUI keeps other calibrated shutters usable and marks pending targets with a spinner in the execute button and a compact queued-target label; the queue position is available in the button tooltip. Calibration requires an idle controller and an empty queue. Manual commands have priority, cancel the automatic sequence and discard all waiting targets; there is no automatic restart. Once accepted, a normal percentage run is completed by the ESP even if the browser is closed. Motor learning/unlearning or end-position changes invalidate that shutter's calibration; disabling positioning or starting OTA aborts automatic movement sequences.

A reference run compensates for an unknown initial position. It cannot protect against an unreceived remote command during the run. Test 25%, 50% and 75% on each calibrated shutter before relying on the estimate.

Percentage targets are also available through [MQTT and Home Assistant](#percentage-targets--home-assistant). Further details: [Positionierung.md](Doc/Positionierung.md) (German).

## Original remote registration

### What is being assigned?

On **Service**, select a shutter and register the original remote's **single channel that is already paired with this motor**. This association lets the ESP update its position estimate and MQTT status when the original remote is used. It does not send a motor teach-in command and does not change actual motor pairing.

No remote model, serial number or bitmask needs to be entered manually. The source is captured from the received radio signal. A source channel can be assigned to several ESP shutters, and each shutter can have **up to five associations**. There are at most **80 distinct sources** overall. Names are limited to **32 Unicode characters**.

### Registering and removing an association

1. Select the intended shutter on **Service** and choose **Original remotes → Add mapping**.
2. Select the appropriate **single channel** on the original remote and press a button, preferably STOP. UP/DOWN can also be captured, but may move the actual motor.
3. Release the button, wait briefly and press the same channel again to confirm it. A long press with repeated telegrams is not the intended confirmation. The command may differ between the two presses; the source channel must match.
4. Name the source and save. It is assigned to the selected shutter. Repeat for other shutters controlled by that source; existing associations are retained.

The list shows only associations for the selected shutter. **Delete** removes only that relationship, leaving associations to other shutters and real motor pairing intact. Capturing an existing source again allows its shared name to be changed; that name is also used for its other assigned shutters.

<img src="./Doc/webUI_remote_01.png" alt="Original remote list" width="720">

<img src="./Doc/webUI_remote_02.png" alt="Remote capture dialog" width="46%"> <img src="./Doc/webUI_remote_03.png" alt="Remote save dialog" width="46%">

### Group buttons and existing configurations

Register individual source channels, not a group selection. Group commands are resolved automatically: the ESP matches the sender identity and the received channel bits against registered single-channel sources, then combines the affected ESP shutters. A group needs no additional entry. Source-channel numbers need not match the ESP shutter numbers.

For example, remote channel 1 can be assigned to ESP shutter 3 and remote channel 4 to ESP shutter 8. A group containing both remote channels updates shutters 3 and 8. Only registered relationships are considered; the ESP cannot infer which motors actually moved from an unregistered group.

Configuration version 7 migrates version-6 single-channel mappings and merges duplicate sources while preserving their targets. Old explicit group mappings are shown as requiring recapture and are not evaluated: capture their individual channels for the appropriate motors. Older serial-prefix-only registrations must also be captured again. Existing imported associations beyond the new five-per-shutter limit are retained, but must be reduced before adding more to that shutter.

Reliable reception is still required. Registration does not make corrupted or missed radio signals reliable. Measurement examples are documented in [remotes.md](Doc/remotes.md).


-----

# MQTT

## Commands

### Shutter

To control the shutters you can use the following mqtt commands.
{UP, OPEN, 0} means, that you can use one of the listed payload commands.

```text
command:    restart ESP
topic:      ../cmd/restart
payload:    none

command:    shutter up
topic:      ../cmd/shutter/1 ... cmd/shutter/16
payload:    {UP, OPEN, 0}

command:    shutter down
topic:      ../cmd/shutter/1 ... cmd/shutter/16
payload:    {DOWN, CLOSE, 1}

command:    shutter stop
topic:      ../cmd/shutter/1 ... cmd/shutter/16
payload:    {STOP, 2}

command:    shutter shade
topic:      ../cmd/shutter/1 ... cmd/shutter/16
payload:    {SHADE, 3}

```

### predefined Group

To control shutters a group you can use the following mqtt commands.
{UP, OPEN, 0} means, that you can use one of the listed payload commands.

```text

command:    group up
topic:      ../cmd/group/1 ... cmd/group/6
payload:    {UP, OPEN, 0}

command:    group down
topic:      ../cmd/group/1 ... cmd/group/6
payload:    {DOWN, CLOSE, 1}

command:    group stop
topic:      ../cmd/group/1 ... cmd/group/6
payload:    {STOP, 2}

command:    group shade
topic:      ../cmd/group/1 ... cmd/group/6
payload:    {SHADE, 3}

```

### Group with bitmask

You can also use a generic group command and provide the bitmask to select the shutters directly.  
The bitmask is a 16-bit number, with the least significant bit (on the right) representing channel 1.  
A set bit means that the channel belongs to this group.  

**Example**: `0000000000010101` means that channels 1, 3, and 5 belong to this group.

As payload, you can use three different formats to represent the same bitmask:

- **Binary**: `0b0000000000010101`
- **Hex**: `0x15`
- **Decimal**: `21`

```text

command:    group up
topic:      ../cmd/group/up
payload:    {0b0000000000010101, 0x15, 21}

command:    group down
topic:      ../cmd/group/down
payload:    {0b0000000000010101, 0x15, 21}

command:    group stop
topic:      ../cmd/group/stop
payload:    {0b0000000000010101, 0x15, 21}

command:    group shade
topic:      ../cmd/group/shade
payload:    {0b0000000000010101, 0x15, 21}

```

## Status

### shutter status

The controller will also send a status **based on the commands**.  

The status is an estimate without motor feedback. Calibrated shutters assume a manual UP/DOWN endpoint only after the full travel time plus reserve; uncalibrated shutters report the expected endpoint immediately. While a calibrated direction is known, the retained status uses `opening` or `closing` during manual UP/DOWN runs, received commands from assigned original remotes, and controller-managed reference, target and calibration runs. These are direction states, not measured position. STOP, SHADE, send errors and a restart with unknown position report `None`. MQTT reconnect republishes the current status. Command codes (0 = UP, 1 = DOWN) are unchanged, not percentage targets.

```text

Status:     Shutter OPEN
topic:      ../status/shutter/1 ... status/shutter/16
payload:    {100}

Status:     Shutter CLOSED
topic:      ../status/shutter/1 ... status/shutter/16
payload:    {0}

Status:     Shutter opening / closing
topic:      ../status/shutter/1 ... status/shutter/16
payload:    {opening} / {closing}

Status:     Shutter SHADE
topic:      ../status/shutter/1 ... status/shutter/16
payload:    {None}
```

> [!IMPORTANT]
> Breaking change: shutter status now uses 0 = closed and 100 = open, reversing the previous scale. Update automations that interpret the old status values. Command codes (0 = UP, 1 = DOWN) have not changed.

### Percentage targets / Home Assistant

With positioning enabled globally and valid channel calibration, `../cmd/position/1` through `/16` accept integer opening targets from 0 (closed) to 100 (open), without retain. The same reference setting as the WebUI is used. Discovery automatically adds percentage control for eligible channels and removes it when disabled or uncalibrated. OPEN/CLOSE/STOP remain available; group percentage moves are not included. Home Assistant's position template ignores nonnumeric states such as `opening`, `closing` and `None`; its state template uses `opening` and `closing` to show the known direction.

### Remotes

Valid received remote commands are published while MQTT is connected under `../status/remote/<full-serial-number>`, for example `../status/remote/0c4b000f`. [Service associations](#original-remote-registration) supply the name and affected ESP shutters. Unassigned sources are reported with `name: "unknown"`; multiple matching sources can appear as `"multiple"`.

`chBin` and `chDec` describe the same **received source-channel mask** as a 16-bit binary string and a decimal value. They are not the target mask of the ESP shutters; the separately stored associations determine those targets.

Topic: `../status/remote/0c74b000f`

```json
{
  "name": "Living room · channel 16",
  "cmd": "UP",
  "chBin": "10000000 00000000",
  "chDec": 32768
}
```

`cmd` can be `UP`, `DOWN`, `STOP` or `SHADE`. In these examples, `../` is a placeholder for the configured MQTT prefix.

## additional information's (read only)

status information about WiFi:

```text
Topic: ESP32-Jarolift-Controller/wifi = {  
    "status":"online",  
    "rssi":"-50",  
    "signal":"90",  
    "ip":"192.168.1.1",  
    "date-time":"01.01.2022 - 10:20:30"  
}
```

## Home Assistant

MQTT discovery for Home Assistant makes it easy to get all values in Home Assistant.
The configured shutters will automatically visible as mqtt device in Home Assistant if HomeAssistant is enabled.

see also the official documentation: <https://www.home-assistant.io/integrations/mqtt/#discovery-messages>

<img src="Doc/webUI_ha2.png" alt="mqtt_ha1" width="75%">

Under **Settings → Integrations → Home Assistant**, enable discovery and configure the discovery topic and device name. MQTT must also be enabled and configured under **Integrations → MQTT**.

<img src="./Doc/webUI_settings_ha.png" alt="Home Assistant settings" width="720">

-----

# Optional Communication

in addition to mqtt there are more communication options.

## System log and radio diagnostics

Open **Diagnostics → System log** to view recorded messages by filter. The system log retains up to **200 entries**.

Open **Diagnostics → Radio diagnostics**, start recording and press a remote button. The shutter may move. The view shows the full radio serial number, the button (UP, DOWN, STOP), the received 16-bit source mask in binary and hexadecimal and signal strength in dBm when available. The chart shows the pulses for the serial number and button.

Recording stops after two minutes or when you leave this view. The reception log shows up to 128 entries, newest first. The count at the end of each row includes repeated frames. Select a row to inspect its pulse trace. **Copy** copies the entire log as plain text. **Save JSON** also includes pulse timings. Assign remotes under **Service**. Reception alone cannot confirm that a motor moved.

<img width="720" src="./Doc/webUI_radio_en.png" alt="Radio diagnostics with sample data">

## Crash diagnostics

Open **Diagnostics → Crash diagnostics** to view, download or delete a saved report in normal operation using the service password. See the [crash diagnostics guide](Doc/Absturzdiagnose.md) for partition requirements and matching firmware ELF archives. Restart is available under **Maintenance**. Original remote associations remain under **Service**.

## Telnet

Telnet provides diagnostic and control commands; `help` lists the available commands. Under **Settings → Access & security → Service access**, set a service password and explicitly enable Telnet. Without a service password, Telnet stays disabled in normal operation, independently of the WebUI password.

Connect with `telnet <ESP-IP-address>` and enter the service password at the password prompt. No username is required. An incorrect password disconnects the client; each new connection requires authentication again. Setup Mode follows the rules under [Access and passwords](#access-and-passwords).

<img style="width: 500px;" src="./Doc/webUI_telnet.png">
