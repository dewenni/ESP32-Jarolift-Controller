
#include <basics.h>
#include <jarolift.h>
#include <shutterPosition.h>
#include <remoteMapping.h>
#include <message.h>
#include <webUI.h>
#include <webUIupdates.h>

static const char *TAG = "WEB"; // LOG TAG
uint8_t srvShutter = 0;

// Log a shutter command with the remote and radio channel it is sent with.
static void logShutterCmd(const char *cmd, uint8_t shutter) {
  const uint8_t remote = config.jaro.ch_remote[shutter];
  ESP_LOGI(TAG, "cmd %s - shutter %u (%s) - remote %u serial %06lx - channel %u", cmd, shutter + 1, config.jaro.ch_name[shutter],
           remote + 1, remote < MAX_REMOTES ? (unsigned long)config.jaro.remote[remote].serial : 0UL, config.jaro.ch_channel[shutter] + 1);
}

// WebUI elements that send radio commands.
static bool isRadioCommand(const char *elementId) {
  static const char *const prefixes[] = {"p01_up_", "p01_down_", "p01_stop_", "p01_shade_", "p02_up_", "p02_down_",
                                         "p02_stop_", "p02_shade_", "p12_learn_", "p12_unlearn_", "p04_up", "p04_down",
                                         "p04_stop", "p04_shade", "p04_cmd_", "p04_position_cmd"};
  for (const char *prefix : prefixes)
    if (strncmp(elementId, prefix, strlen(prefix)) == 0) return true;
  return false;
}

/**
 * *******************************************************************
 * @brief   callback function for web elements
 * @param   elementID
 * @param   value
 * @return  none
 * *******************************************************************/
void webCallback(const char *elementId, const char *value) {

  ESP_LOGD(TAG, "Received - Element ID: %s", elementId);
  if (setupMode && isRadioCommand(elementId)) {
    ESP_LOGW(TAG, "setup mode: radio is off, %s ignored", elementId);
    webUI.wsShowInfoMsg(WEB_TXT::SETUP_MODE_NO_RADIO[config.lang]);
    return;
  }
  if (strcmp(elementId, "remote_mapping_cmd") == 0) {remoteMappingWebCommand(value); return;}
  if (strcmp(elementId, "p04_position_cmd") == 0) {shutterPositionWebCommand(value); return;}
  if (strcmp(elementId, "cfg_position_enable") == 0) {
    config.position.enable = EspStrUtil::stringToBool(value);
    if (!config.position.enable) shutterPositionManual(ALL_SHUTTERS);
    return;
  }

  if (strcmp(elementId, "cfg_position_reference") == 0) {
    config.position.reference = EspStrUtil::stringToBool(value);
    return;
  }

  if (webUI.handleConfigFileCommand(elementId, value)) return;

  // ------------------------------------------------------------------
  // GitHub / Version
  // ------------------------------------------------------------------

  // Github Check Version
  if (strcmp(elementId, "check_git_version") == 0 || strcmp(elementId, "p11_check_git_btn") == 0) {
    requestGitHubVersion();
  }
  // Github Update
  if (strcmp(elementId, "p00_update_btn") == 0) {
    requestGitHubUpdate();
  }
  // OTA-Confirm
  if (strcmp(elementId, "p00_ota_confirm_btn") == 0) {
    webUI.wsUpdateWebDialog("ota_update_done_dialog", "close");
    EspSysUtil::RestartReason::saveLocal("ota update");
    yield();
    delay(1000);
    yield();
    ESP.restart();
  }

  // ------------------------------------------------------------------
  // Settings callback
  // ------------------------------------------------------------------

  // WiFi
  if (strcmp(elementId, "p12_wifi_ssid_scan_cmd") == 0) {
    requestWiFiSsidScan();
  }
  if (strcmp(elementId, "p12_wifi_ap_scan_cmd") == 0) {
    requestWiFiApScan(value);
  }
  if (strcmp(elementId, "cfg_wifi_bssid") == 0) {
    if (!setWiFiBssid(value)) {
      webUI.wsUpdateWebText("cfg_wifi_bssid", config.wifi.bssid, true);
    }
  }
  if (strcmp(elementId, "cfg_wifi_enable") == 0) {
    config.wifi.enable = EspStrUtil::stringToBool(value);
  }
  if (strcmp(elementId, "cfg_wifi_hostname") == 0) {
    snprintf(config.wifi.hostname, sizeof(config.wifi.hostname), "%s", value);
  }
  if (strcmp(elementId, "cfg_wifi_ssid") == 0) {
    if (strcmp(config.wifi.ssid, value) != 0) {
      setWiFiBssid("");
      webUI.wsUpdateWebText("cfg_wifi_bssid", "", true);
    }
    snprintf(config.wifi.ssid, sizeof(config.wifi.ssid), "%s", value);
  }
  if (strcmp(elementId, "cfg_wifi_password") == 0) {
    snprintf(config.wifi.password, sizeof(config.wifi.password), "%s", value);
  }
  if (strcmp(elementId, "cfg_wifi_static_ip") == 0) {
    config.wifi.static_ip = EspStrUtil::stringToBool(value);
  }
  if (strcmp(elementId, "cfg_wifi_ipaddress") == 0) {
    snprintf(config.wifi.ipaddress, sizeof(config.wifi.ipaddress), "%s", value);
  }
  if (strcmp(elementId, "cfg_wifi_subnet") == 0) {
    snprintf(config.wifi.subnet, sizeof(config.wifi.subnet), "%s", value);
  }
  if (strcmp(elementId, "cfg_wifi_gateway") == 0) {
    snprintf(config.wifi.gateway, sizeof(config.wifi.gateway), "%s", value);
  }
  if (strcmp(elementId, "cfg_wifi_dns") == 0) {
    snprintf(config.wifi.dns, sizeof(config.wifi.dns), "%s", value);
  }

  // Ethernet
  if (strcmp(elementId, "cfg_eth_enable") == 0) {
    config.eth.enable = EspStrUtil::stringToBool(value);
  }
  if (strcmp(elementId, "cfg_eth_hostname") == 0) {
    snprintf(config.eth.hostname, sizeof(config.eth.hostname), "%s", value);
  }
  if (strcmp(elementId, "cfg_eth_type") == 0) {
    config.eth.type = strtoul(value, NULL, 10) == ETH_TYPE_LAN8720 ? ETH_TYPE_LAN8720 : ETH_TYPE_W5500;
  }
  if (strcmp(elementId, "cfg_eth_phy_addr") == 0) {
    config.eth.phy_addr = strtoul(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_eth_gpio_power") == 0) {
    config.eth.gpio_power = strtol(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_eth_gpio_mdc") == 0) {
    config.eth.gpio_mdc = strtol(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_eth_gpio_mdio") == 0) {
    config.eth.gpio_mdio = strtol(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_eth_clk_mode") == 0) {
    config.eth.clk_mode = strtoul(value, NULL, 10) & 3;
  }
  if (strcmp(elementId, "cfg_eth_gpio_sck") == 0) {
    config.eth.gpio_sck = strtoul(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_eth_gpio_mosi") == 0) {
    config.eth.gpio_mosi = strtoul(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_eth_gpio_miso") == 0) {
    config.eth.gpio_miso = strtoul(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_eth_gpio_cs") == 0) {
    config.eth.gpio_cs = strtoul(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_eth_gpio_irq") == 0) {
    config.eth.gpio_irq = strtoul(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_eth_gpio_rst") == 0) {
    config.eth.gpio_rst = strtoul(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_eth_static_ip") == 0) {
    config.eth.static_ip = EspStrUtil::stringToBool(value);
  }
  if (strcmp(elementId, "cfg_eth_ipaddress") == 0) {
    snprintf(config.eth.ipaddress, sizeof(config.eth.ipaddress), "%s", value);
  }
  if (strcmp(elementId, "cfg_eth_subnet") == 0) {
    snprintf(config.eth.subnet, sizeof(config.eth.subnet), "%s", value);
  }
  if (strcmp(elementId, "cfg_eth_gateway") == 0) {
    snprintf(config.eth.gateway, sizeof(config.eth.gateway), "%s", value);
  }
  if (strcmp(elementId, "cfg_eth_dns") == 0) {
    snprintf(config.eth.dns, sizeof(config.eth.dns), "%s", value);
  }

  // Authentication
  if (strcmp(elementId, "cfg_auth_enable") == 0) {
    bool enable = EspStrUtil::stringToBool(value);
    if (enable && (!config.auth.user[0] || !config.auth.password[0])) {
      webUI.wsShowInfoMsg(config.lang == 0 ? "Zuerst WebUI-Benutzername und Passwort eingeben." : "Enter the WebUI username and password first.");
      webUI.wsUpdateWebState("cfg_auth_enable", false);
      return;
    }
    config.auth.enable = enable;
    applyWebAccessSettings();
  }
  if (strcmp(elementId, "cfg_auth_user") == 0) {
    if ((config.auth.enable && value[0] == '\0') || strlen(value) >= 64) return;
    snprintf(config.auth.user, sizeof(config.auth.user), "%s", value);
    applyWebAccessSettings();
  }
  if (strcmp(elementId, "cfg_auth_password") == 0) {
    if ((config.auth.enable && value[0] == '\0') || strlen(value) >= 64) return;
    snprintf(config.auth.password, sizeof(config.auth.password), "%s", value);
    applyWebAccessSettings();
  }

  if (strcmp(elementId, "cfg_service_password") == 0) {
    if (strlen(value) >= sizeof(config.service.password)) return;
    snprintf(config.service.password, sizeof(config.service.password), "%s", value);
  }
  if (strcmp(elementId, "cfg_service_telnet_enable") == 0) {
    config.service.telnet_enable = EspStrUtil::stringToBool(value);
  }

  // NTP-Server
  if (strcmp(elementId, "cfg_ntp_enable") == 0) {
    config.ntp.enable = EspStrUtil::stringToBool(value);
  }
  if (strcmp(elementId, "cfg_ntp_server") == 0) {
    snprintf(config.ntp.server, sizeof(config.ntp.server), "%s", value);
  }
  if (strcmp(elementId, "cfg_ntp_tz") == 0) {
    snprintf(config.ntp.tz, sizeof(config.ntp.tz), "%s", value);
  }

  // GEO-Location
  if (strcmp(elementId, "cfg_geo_latitude") == 0) {
    config.geo.latitude = atof(value);
  }
  if (strcmp(elementId, "cfg_geo_longitude") == 0) {
    config.geo.longitude = atof(value);
  }

  // MQTT
  if (strcmp(elementId, "p12_mqtt_test_btn") == 0) {
    mqttReconnect();
    if (mqttIsReconnecting()) {
      webUI.wsUpdateWebText("p12_mqtt_connection", WEB_TXT::CONNECTING[config.lang], true);
      webUI.wsUpdateWebText("p12_mqtt_connection_state", "connecting", false);
      webUI.wsUpdateWebText("p09_mqtt_connection", WEB_TXT::CONNECTING[config.lang], false);
    }
  }
  if (strcmp(elementId, "cfg_mqtt_enable") == 0) {
    config.mqtt.enable = EspStrUtil::stringToBool(value);
  }
  if (strcmp(elementId, "cfg_mqtt_server") == 0) {
    snprintf(config.mqtt.server, sizeof(config.mqtt.server), "%s", value);
  }
  if (strcmp(elementId, "cfg_mqtt_port") == 0) {
    config.mqtt.port = strtoul(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_mqtt_topic") == 0) {
    snprintf(config.mqtt.topic, sizeof(config.mqtt.topic), "%s", value);
  }
  if (strcmp(elementId, "cfg_mqtt_user") == 0) {
    snprintf(config.mqtt.user, sizeof(config.mqtt.user), "%s", value);
  }
  if (strcmp(elementId, "cfg_mqtt_password") == 0) {
    snprintf(config.mqtt.password, sizeof(config.mqtt.password), "%s", value);
  }
  if (strcmp(elementId, "cfg_mqtt_ha_enable") == 0) {
    config.mqtt.ha_enable = EspStrUtil::stringToBool(value);
  }
  if (strcmp(elementId, "cfg_mqtt_ha_topic") == 0) {
    snprintf(config.mqtt.ha_topic, sizeof(config.mqtt.ha_topic), "%s", value);
  }
  if (strcmp(elementId, "cfg_mqtt_ha_device") == 0) {
    snprintf(config.mqtt.ha_device, sizeof(config.mqtt.ha_device), "%s", value);
  }

  // Homee
  if (strcmp(elementId, "cfg_homee_enable") == 0) {
    config.homee.enable = EspStrUtil::stringToBool(value);
  }
  if (strcmp(elementId, "cfg_homee_third_position") == 0) {
    config.homee.thirdPosition = EspStrUtil::stringToBool(value);
  }

  // Hardware
  if (strcmp(elementId, "cfg_gpio_gdo0") == 0) {
    config.gpio.gdo0 = strtoul(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_gpio_gdo2") == 0) {
    config.gpio.gdo2 = strtoul(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_gpio_sck") == 0) {
    config.gpio.sck = strtoul(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_gpio_miso") == 0) {
    config.gpio.miso = strtoul(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_gpio_mosi") == 0) {
    config.gpio.mosi = strtoul(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_gpio_cs") == 0) {
    config.gpio.cs = strtoul(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_gpio_led_setup") == 0) {
    config.gpio.led_setup = strtoul(value, NULL, 10);
  }

  // Jarolift settings
  if (strcmp(elementId, "cfg_jaro_masterMSB") == 0) {
    config.jaro.masterMSB = strtoul(value, NULL, 16);
    jaroCmdReInit();
  }
  if (strcmp(elementId, "cfg_jaro_masterLSB") == 0) {
    config.jaro.masterLSB = strtoul(value, NULL, 16);
    jaroCmdReInit();
  }
  // Remotes 1-MAX_REMOTES: name, base serial, device counter
  for (int r = 0; r < MAX_REMOTES; r++) {
    char nameId[32];
    char serialId[32];
    char devCntId[32];
    snprintf(nameId, sizeof(nameId), "cfg_jaro_remote_%d_name", r);
    snprintf(serialId, sizeof(serialId), "cfg_jaro_remote_%d_serial", r);
    snprintf(devCntId, sizeof(devCntId), "p12_jaro_devcnt_%d", r);

    if (strcmp(elementId, nameId) == 0) {
      snprintf(config.jaro.remote[r].name, sizeof(config.jaro.remote[r].name), "%s", value);
    }
    if (strcmp(elementId, serialId) == 0) {
      const size_t digits = strspn(value, "0123456789abcdefABCDEF");
      const uint32_t serial = strtoul(value, nullptr, 16);
      // Two remotes with one serial would invalidate each other's counters.
      bool duplicate = false;
      for (int other = 0; other < MAX_REMOTES; other++)
        if (other != r && serial != 0 && config.jaro.remote[other].serial == serial)
          duplicate = true;
      if (digits == 0 || digits > 6 || value[digits] != '\0' || duplicate) {
        char current[7];
        snprintf(current, sizeof(current), "%06lx", (unsigned long)(config.jaro.remote[r].serial & 0x00FFFFFFUL));
        webUI.wsUpdateWebText(elementId, current, true);
        webUI.wsShowInfoMsg(WEB_TXT::SERIAL_INVALID[config.lang]);
        return;
      }
      config.jaro.remote[r].serial = serial;
      jaroCmdReInit();
    }
    if (strcmp(elementId, devCntId) == 0) {
      jaroCmdSetDevCnt(r, strtoul(value, NULL, 10));
    }
  }
  if (strcmp(elementId, "cfg_jaro_learn_mode") == 0) {
    config.jaro.learn_mode = EspStrUtil::stringToBool(value);
    jaroCmdReInit();
  }

  // Shutter 1-MAX_SHUTTERS
  for (int i = 0; i < MAX_SHUTTERS; i++) {
    char enableId[32];
    char nameId[32];
    char remoteId[32];
    char channelId[32];
    char learnId[32];
    char unlearnId[32];
    char cmdUpId[32];
    char cmdDownId[32];
    char cmdStopId[32];
    char cmdShadeId[32];

    snprintf(enableId, sizeof(enableId), "cfg_jaro_ch_enable_%d", i);
    snprintf(nameId, sizeof(nameId), "cfg_jaro_ch_name_%d", i);
    snprintf(remoteId, sizeof(remoteId), "cfg_jaro_ch_remote_%d", i);
    snprintf(channelId, sizeof(channelId), "cfg_jaro_ch_channel_%d", i);
    snprintf(unlearnId, sizeof(unlearnId), "p12_unlearn_%d", i);
    snprintf(learnId, sizeof(learnId), "p12_learn_%d", i);

    snprintf(cmdUpId, sizeof(cmdUpId), "p01_up_%d", i);
    snprintf(cmdDownId, sizeof(cmdDownId), "p01_down_%d", i);
    snprintf(cmdStopId, sizeof(cmdStopId), "p01_stop_%d", i);
    snprintf(cmdShadeId, sizeof(cmdShadeId), "p01_shade_%d", i);

    if (strcmp(elementId, enableId) == 0) {
      config.jaro.ch_enable[i] = EspStrUtil::stringToBool(value);
    }
    if (strcmp(elementId, nameId) == 0) {
      snprintf(config.jaro.ch_name[i], sizeof(config.jaro.ch_name[i]), "%s", value);
    }
    if (strcmp(elementId, remoteId) == 0 || strcmp(elementId, channelId) == 0) {
      const unsigned long number = strtoul(value, NULL, 10);
      const bool remote = strcmp(elementId, remoteId) == 0;
      if (number < (remote ? MAX_REMOTES : REMOTE_CHANNELS)) {
        shutterPositionManual(shutterBit(i));
        (remote ? config.jaro.ch_remote[i] : config.jaro.ch_channel[i]) = number;
      }
    }
    if (strcmp(elementId, unlearnId) == 0) {
      jaroCmd(CMD_UNLEARN, i);
      logShutterCmd("UNLEARN", i);
      webUI.wsShowInfoMsg(WEB_TXT::CMD_UNLEARN[config.lang]);
    }
    if (strcmp(elementId, learnId) == 0) {
      jaroCmd(CMD_LEARN, i);
      logShutterCmd("LEARN", i);
      webUI.wsShowInfoMsg(WEB_TXT::CMD_LEARN[config.lang]);
    }
    if (strcmp(elementId, cmdUpId) == 0) {
      logShutterCmd("UP", i);
      jaroCmd(CMD_UP, i);
      webUI.wsShowInfoMsg(WEB_TXT::SHUTTER_CMD_UP[config.lang]);
    }
    if (strcmp(elementId, cmdStopId) == 0) {
      logShutterCmd("STOP", i);
      jaroCmd(CMD_STOP, i);
      webUI.wsShowInfoMsg(WEB_TXT::SHUTTER_CMD_STOP[config.lang]);
    }
    if (strcmp(elementId, cmdDownId) == 0) {
      logShutterCmd("DOWN", i);
      jaroCmd(CMD_DOWN, i);
      webUI.wsShowInfoMsg(WEB_TXT::SHUTTER_CMD_DOWN[config.lang]);
    }
    if (strcmp(elementId, cmdShadeId) == 0) {
      logShutterCmd("SHADE", i);
      jaroCmd(CMD_SHADE, i);
      webUI.wsShowInfoMsg(WEB_TXT::SHUTTER_CMD_SHADE[config.lang]);
    }
  }

  // group 1-MAX_GROUPS
  for (int i = 0; i < MAX_GROUPS; i++) {
    char enableId[32];
    char nameId[32];
    char maskId[32];
    char cmdUpId[32];
    char cmdDownId[32];
    char cmdStopId[32];
    char cmdShadeId[32];

    snprintf(enableId, sizeof(enableId), "cfg_jaro_grp_enable_%d", i);
    snprintf(nameId, sizeof(nameId), "cfg_jaro_grp_name_%d", i);
    snprintf(maskId, sizeof(maskId), "cfg_jaro_grp_mask_%d", i);

    snprintf(cmdUpId, sizeof(cmdUpId), "p02_up_%d", i);
    snprintf(cmdDownId, sizeof(cmdDownId), "p02_down_%d", i);
    snprintf(cmdStopId, sizeof(cmdStopId), "p02_stop_%d", i);
    snprintf(cmdShadeId, sizeof(cmdShadeId), "p02_shade_%d", i);

    if (strcmp(elementId, enableId) == 0) {
      config.jaro.grp_enable[i] = EspStrUtil::stringToBool(value);
    }
    if (strcmp(elementId, nameId) == 0) {
      snprintf(config.jaro.grp_name[i], sizeof(config.jaro.grp_name[i]), "%s", value);
    }
    if (strcmp(elementId, maskId) == 0) {
      config.jaro.grp_mask[i] = strtoul(value, NULL, 2);
    }
    if (strcmp(elementId, cmdUpId) == 0) {
      ESP_LOGI(TAG, "cmd UP - group %i", i + 1);
      jaroCmd(CMD_GRP_UP, config.jaro.grp_mask[i]);
      webUI.wsShowInfoMsg(WEB_TXT::GROUP_CMD_UP[config.lang]);
    }
    if (strcmp(elementId, cmdStopId) == 0) {
      ESP_LOGI(TAG, "cmd STOP - group %i", i + 1);
      jaroCmd(CMD_GRP_STOP, config.jaro.grp_mask[i]);
      webUI.wsShowInfoMsg(WEB_TXT::GROUP_CMD_STOP[config.lang]);
    }
    if (strcmp(elementId, cmdDownId) == 0) {
      ESP_LOGI(TAG, "cmd DOWN - group %i", i + 1);
      jaroCmd(CMD_GRP_DOWN, config.jaro.grp_mask[i]);
      webUI.wsShowInfoMsg(WEB_TXT::GROUP_CMD_DOWN[config.lang]);
    }
    if (strcmp(elementId, cmdShadeId) == 0) {
      ESP_LOGI(TAG, "cmd SHADE - group %i", i + 1);
      jaroCmd(CMD_GRP_SHADE, config.jaro.grp_mask[i]);
      webUI.wsShowInfoMsg(WEB_TXT::GROUP_CMD_SHADE[config.lang]);
    }
  }

  // Timer 1-6
  for (int i = 0; i < 6; i++) {
    char enableId[32];
    char typeId[32];
    char timeValueId[32];
    char offsetValueId[32];
    char cmdId[32];
    char maskId[32];

    char mondayId[32];
    char tuesdayId[32];
    char wednesdayId[32];
    char thursdayId[32];
    char fridayId[32];
    char saturdayId[32];
    char sundayId[32];

    char useMinTime[32];
    char minTimeValueId[32];
    char useMaxTime[32];
    char maxTimeValueId[32];

    snprintf(enableId, sizeof(enableId), "cfg_timer_%d_enable", i);
    snprintf(typeId, sizeof(typeId), "cfg_timer_%d_type", i);
    snprintf(timeValueId, sizeof(timeValueId), "cfg_timer_%d_time_value", i);
    snprintf(offsetValueId, sizeof(offsetValueId), "cfg_timer_%d_offset_value", i);
    snprintf(cmdId, sizeof(cmdId), "cfg_timer_%d_cmd", i);
    snprintf(maskId, sizeof(maskId), "cfg_timer_%d_grp_mask", i);

    snprintf(mondayId, sizeof(mondayId), "cfg_timer_%d_monday", i);
    snprintf(tuesdayId, sizeof(tuesdayId), "cfg_timer_%d_tuesday", i);
    snprintf(wednesdayId, sizeof(wednesdayId), "cfg_timer_%d_wednesday", i);
    snprintf(thursdayId, sizeof(thursdayId), "cfg_timer_%d_thursday", i);
    snprintf(fridayId, sizeof(fridayId), "cfg_timer_%d_friday", i);
    snprintf(saturdayId, sizeof(saturdayId), "cfg_timer_%d_saturday", i);
    snprintf(sundayId, sizeof(sundayId), "cfg_timer_%d_sunday", i);

    snprintf(useMinTime, sizeof(useMinTime), "cfg_timer_%d_use_min_time", i);
    snprintf(useMaxTime, sizeof(useMaxTime), "cfg_timer_%d_use_max_time", i);
    snprintf(minTimeValueId, sizeof(minTimeValueId), "cfg_timer_%d_min_time_value", i);
    snprintf(maxTimeValueId, sizeof(maxTimeValueId), "cfg_timer_%d_max_time_value", i);

    if (strcmp(elementId, enableId) == 0) {
      config.timer[i].enable = EspStrUtil::stringToBool(value);
    } else if (strcmp(elementId, typeId) == 0) {
      config.timer[i].type = atoi(value);
    } else if (strcmp(elementId, timeValueId) == 0) {
      snprintf(config.timer[i].time_value, sizeof(config.timer[i].time_value), "%s", value);
    } else if (strcmp(elementId, offsetValueId) == 0) {
      config.timer[i].offset_value = atoi(value);
    } else if (strcmp(elementId, cmdId) == 0) {
      config.timer[i].cmd = atoi(value);
    } else if (strcmp(elementId, maskId) == 0) {
      config.timer[i].grp_mask = strtoul(value, NULL, 2);
    }

    else if (strcmp(elementId, mondayId) == 0) {
      config.timer[i].monday = EspStrUtil::stringToBool(value);
    } else if (strcmp(elementId, tuesdayId) == 0) {
      config.timer[i].tuesday = EspStrUtil::stringToBool(value);
    } else if (strcmp(elementId, wednesdayId) == 0) {
      config.timer[i].wednesday = EspStrUtil::stringToBool(value);
    } else if (strcmp(elementId, thursdayId) == 0) {
      config.timer[i].thursday = EspStrUtil::stringToBool(value);
    } else if (strcmp(elementId, fridayId) == 0) {
      config.timer[i].friday = EspStrUtil::stringToBool(value);
    } else if (strcmp(elementId, saturdayId) == 0) {
      config.timer[i].saturday = EspStrUtil::stringToBool(value);
    } else if (strcmp(elementId, sundayId) == 0) {
      config.timer[i].sunday = EspStrUtil::stringToBool(value);
    }

    else if (strcmp(elementId, useMinTime) == 0) {
      config.timer[i].use_min_time = EspStrUtil::stringToBool(value);
    } else if (strcmp(elementId, useMaxTime) == 0) {
      config.timer[i].use_max_time = EspStrUtil::stringToBool(value);
    } else if (strcmp(elementId, minTimeValueId) == 0) {
      snprintf(config.timer[i].min_time_value, sizeof(config.timer[i].min_time_value), "%s", value);
    } else if (strcmp(elementId, maxTimeValueId) == 0) {
      snprintf(config.timer[i].max_time_value, sizeof(config.timer[i].max_time_value), "%s", value);
    }
  }

  // Shutter Service commands
  if (strcmp(elementId, "p04_selected_shutter") == 0) {
    char *end;
    const long channel = strtol(value, &end, 10);
    if (value[0] < '0' || value[0] > '9' || *end != '\0' || channel >= MAX_SHUTTERS) {
      webUI.wsUpdateWebText(elementId, static_cast<long>(srvShutter), true);
      return;
    }
    srvShutter = static_cast<uint8_t>(channel);
    ESP_LOGD(TAG, "selected service shutter: %i", srvShutter);
  }
  if (strcmp(elementId, "p04_up") == 0) {
    jaroCmd(CMD_UP, srvShutter);
    webUI.wsShowInfoMsg(WEB_TXT::SHUTTER_CMD_UP[config.lang]);
  }
  if (strcmp(elementId, "p04_stop") == 0) {
    jaroCmd(CMD_STOP, srvShutter);
    webUI.wsShowInfoMsg(WEB_TXT::SHUTTER_CMD_STOP[config.lang]);
  }
  if (strcmp(elementId, "p04_down") == 0) {
    jaroCmd(CMD_DOWN, srvShutter);
    webUI.wsShowInfoMsg(WEB_TXT::SHUTTER_CMD_DOWN[config.lang]);
  }
  if (strcmp(elementId, "p04_shade") == 0) {
    jaroCmd(CMD_SHADE, srvShutter);
    webUI.wsShowInfoMsg(WEB_TXT::SHUTTER_CMD_SHADE[config.lang]);
  }
  if (strcmp(elementId, "p04_cmd_set_shade") == 0) {
    jaroCmd(CMD_SET_SHADE, srvShutter);
    webUI.wsShowInfoMsg(WEB_TXT::CMD_SET_SHADE[config.lang]);
  }
  if (strcmp(elementId, "p04_cmd_end_up_set") == 0) {
    jaroCmd(CMD_SET_END_POINT_UP, srvShutter);
    webUI.wsShowInfoMsg(WEB_TXT::CMD_SET_ENDPOINT_UP[config.lang]);
  }
  if (strcmp(elementId, "p04_cmd_end_down_set") == 0) {
    jaroCmd(CMD_SET_END_POINT_DOWN, srvShutter);
    webUI.wsShowInfoMsg(WEB_TXT::CMD_SET_ENDPOINT_DOWN[config.lang]);
  }
  if (strcmp(elementId, "p04_cmd_end_up_delete") == 0) {
    jaroCmd(CMD_DEL_END_POINT_UP, srvShutter);
    webUI.wsShowInfoMsg(WEB_TXT::CMD_DEL_ENDPOINT_UP[config.lang]);
  }
  if (strcmp(elementId, "p04_cmd_end_down_delete") == 0) {
    jaroCmd(CMD_DEL_END_POINT_DOWN, srvShutter);
    webUI.wsShowInfoMsg(WEB_TXT::CMD_DEL_ENDPOINT_DOWN[config.lang]);
  }

  // Language
  if (strcmp(elementId, "cfg_lang") == 0) {
    config.lang = clampLanguageIndex(strtol(value, nullptr, 10));
    updateAllElements();
  }

  // Restart (and save)
  if (strcmp(elementId, "restartAction") == 0) {
    shutterPositionManual(ALL_SHUTTERS);
    EspSysUtil::RestartReason::saveLocal("webUI command");
    configSaveToFile();
    delay(1000);
    ESP.restart();
  }

  // Logger
  if (strcmp(elementId, "cfg_logger_enable") == 0) {
    config.log.enable = EspStrUtil::stringToBool(value);
  }
  if (strcmp(elementId, "cfg_logger_level") == 0) {
    config.log.level = strtoul(value, NULL, 10);
    setLogLevel(config.log.level);
    clearLogBuffer();
    webUI.wsUpdateWebLog("", "clr_log"); // clear log
  }
  if (strcmp(elementId, "cfg_logger_order") == 0) {
    config.log.order = strtoul(value, NULL, 10);
    webUI.wsUpdateWebLog("", "clr_log"); // clear log
    webReadLogBuffer();
  }
  if (strcmp(elementId, "p10_log_clr_btn") == 0) {
    clearLogBuffer();
    webUI.wsUpdateWebLog("", "clr_log"); // clear log
  }
  if (strcmp(elementId, "refresh_log") == 0 || strcmp(elementId, "p10_log_refresh_btn") == 0) {
    webReadLogBuffer();
  }
}