// Keep the existing server-driven error element in the visible header.
function initJaroliftHeaderError() {
  const error = document.getElementById("errorBar");
  const desktop = document.querySelector(".app-header .app-modes");
  const mobile = document.querySelector(".topMenu");
  const narrow = window.matchMedia("(max-width: 768px)");
  const update = () => {
    const host = narrow.matches ? mobile : desktop;
    if (error.parentElement !== host) host.append(error);
  };
  narrow.addEventListener("change", update);
  update();
}

function initPageHeader() {
  const status = document.querySelector(".app-connection-actions");
  const indicator = document.getElementById("p00_web_connection");
  const label = document.getElementById("p00_web_connection_text");
  const reload = document.getElementById("p99_reloadButton");
  const desktop = document.querySelector(".app-header");
  const mobile = document.querySelector(".topMenu");
  const content = document.querySelector(".home-section");
  const narrow = window.matchMedia("(max-width: 768px)");
  const controls = document.querySelectorAll("[data-connection-required]");
  const layout = () => {
    const host = narrow.matches ? mobile : desktop;
    if (status.parentElement !== host) host.append(status);
    if (narrow.matches) content.style.top = (mobile.getBoundingClientRect().bottom + 20) + "px";
    else content.style.removeProperty("top");
  };
  const update = () => {
    const connected = !!(typeof ws !== "undefined" && ws && ws.readyState === WebSocket.OPEN);
    const language = document.getElementById("cfg_lang").value === "1" ? "en" : "de";
    const key = connected ? "ui_connected" : "ui_disconnected";
    indicator.classList.toggle("is-connected", connected);
    label.dataset.i18n = key;
    label.textContent = (connected ? user_translations.ui_connected : user_translations.ui_disconnected)[language];
    reload.hidden = connected || isGitHubPages();
    reload.title = reload.ariaLabel = user_translations.ui_reload[language];
    // Inert preserves individual disabled states set by the ESP on reconnect.
    controls.forEach(control => { control.inert = !connected && !isGitHubPages(); });
    layout();
  };
  window.addEventListener("webui:connected", update);
  // Retain the existing library's reconnect signal without displaying a footer bar.
  new MutationObserver(update).observe(document.getElementById("connectionLostBar"), {
    attributes: true, attributeFilter: ["style", "class"],
  });
  document.getElementById("cfg_lang").addEventListener("change", update);
  narrow.addEventListener("change", layout);
  new ResizeObserver(layout).observe(mobile);
  update();
}

function initMobileNavigation() {
  const menu = document.getElementById("topMenuDropdown").parentElement;
  // Close explicitly without Pico's full-screen summary pseudo-element.
  document.addEventListener("click", event => {
    if (!menu.contains(event.target) || event.target.closest("a[data-tab]")) menu.open = false;
  });
  menu.addEventListener("keydown", event => {
    if (event.key === "Escape") {
      menu.open = false;
      menu.querySelector("summary").focus();
    }
  });
}

function initHomeAssistantSettings() {
  const mqtt = document.getElementById("cfg_mqtt_enable");
  const section = document.getElementById("p12_ha_settings");
  const update = () => {
    document.getElementById("p12_ha_mqtt_warning").hidden = mqtt.checked;
  };
  mqtt.addEventListener("change", update);
  section.addEventListener("toggle", update);
  document.getElementById("p12_ha_mqtt_link").addEventListener("click", event => {
    event.preventDefault();
    const target = document.getElementById("p12_mqtt_settings");
    target.open = true;
    target.scrollIntoView({ block: "nearest" });
    mqtt.focus({ preventScroll: true });
  });
  update();
}

function initMqttConnectionStatus() {
  const input = document.getElementById("p12_mqtt_connection");
  const state = document.getElementById("p12_mqtt_connection_state");
  const update = () => {
    if (state.textContent === "connected") {
      input.setAttribute("aria-invalid", "false");
    } else if (state.textContent === "disconnected") {
      input.setAttribute("aria-invalid", "true");
    } else {
      input.removeAttribute("aria-invalid");
    }
  };
  new MutationObserver(update).observe(state, {
    childList: true,
    characterData: true,
    subtree: true,
  });
  update();
}

function validateHost(input) {
  input.value = input.value.trim();
  if (/^[\d.]+$/.test(input.value)) {
    validateIP(input);
    return;
  }
  const hostPattern =
    /^[a-zA-Z0-9]([a-zA-Z0-9\-]{0,61}[a-zA-Z0-9])?(\.[a-zA-Z0-9]([a-zA-Z0-9\-]{0,61}[a-zA-Z0-9])?)*$/;
  if (!hostPattern.test(input.value)) {
    input.setAttribute("aria-invalid", "true");
  } else {
    input.setAttribute("aria-invalid", "false");
    sendData(input.id, input.value);
  }
}

document.addEventListener("DOMContentLoaded", function () {
  // call functions on refresh
  initPageHeader();
  initJaroliftHeaderError();
  initMobileNavigation();
  initHomeAssistantSettings();
  initInformationPages();
  initMqttConnectionStatus();
  initWiFiApDialog();
  initWiFiSsidDialog();
  loadSimulatedData();
  setupBitmaskDialog();
  autoRefreshLog();
});

// Shutter masks: MAX_SHUTTERS in include/config.h.
const MASK_BITS = 32;

let shutterPickerInput = null; // hidden mask input of the group/timer being edited

function shutterText(key) {
  return user_translations[key]?.[document.getElementById("cfg_lang")?.value === "1" ? "en" : "de"] || key;
}

function maskOf(input) {
  return parseInt(input.value || "0", 2) >>> 0;
}

// Show the names of the selected shutters next to the hidden mask input.
function renderShutterSelection(input) {
  const chips = input.parentElement?.querySelector(".shutter-chips");
  if (!chips) return;
  const mask = maskOf(input);
  chips.replaceChildren();
  for (let i = 0; i < MASK_BITS; i++) {
    if (((mask >>> i) & 1) === 0) continue;
    const chip = document.createElement("span");
    chip.textContent = document.getElementById(`cfg_jaro_ch_name_${i}`)?.value.trim() || `${shutterText("shutter")} ${i + 1}`;
    chips.append(chip);
  }
  if (!chips.childElementCount) {
    const empty = document.createElement("span");
    empty.className = "shutter-chips-empty";
    empty.textContent = shutterText("no_shutters");
    chips.append(empty);
  }
}

function renderShutterSelections() {
  document.querySelectorAll(".bitmask-input").forEach(renderShutterSelection);
}

// Shutter picker for groups and timers; only enabled shutters are listed.
function openShutterPicker(inputId) {
  const input = document.getElementById(inputId);
  if (!input) return;
  shutterPickerInput = input;
  const mask = maskOf(input);
  for (let i = 0; i < MASK_BITS; i++) {
    const checkbox = document.getElementById(`channel-${i}`);
    if (checkbox) checkbox.checked = checkbox.parentElement.style.display !== "none" && ((mask >>> i) & 1) === 1;
  }
  document.getElementById("bitmask_dialog").showModal();
}

function setupBitmaskDialog() {
  const bitmaskDialog = document.getElementById("bitmask_dialog");

  document.getElementById("apply_bitmask").addEventListener("click", () => {
    let bitmask = 0;
    for (let i = 0; i < MASK_BITS; i++) {
      const checkbox = document.getElementById(`channel-${i}`);
      if (checkbox && checkbox.checked) bitmask = (bitmask | (1 << i)) >>> 0;
    }
    if (shutterPickerInput) {
      // Hidden inputs have no blur event: send the new mask directly.
      shutterPickerInput.value = bitmask.toString(2).padStart(MASK_BITS, "0");
      sendData(shutterPickerInput.id, shutterPickerInput.value);
      renderShutterSelection(shutterPickerInput);
    }
    bitmaskDialog.close();
  });

  document.getElementById("close_bitmask_dialog").addEventListener("click", () => bitmaskDialog.close());

  // Refresh the names after configuration loads, language changes and renames.
  const updateUIOriginal = updateUI;
  updateUI = function (...args) {
    const result = updateUIOriginal.apply(this, args);
    renderShutterSelections();
    return result;
  };
  const localizePageOriginal = localizePage;
  localizePage = function (...args) {
    const result = localizePageOriginal.apply(this, args);
    renderShutterSelections();
    return result;
  };
  document.addEventListener("input", (event) => {
    if (event.target.id?.startsWith("cfg_jaro_ch_name_")) renderShutterSelections();
  });
  renderShutterSelections();
}

async function loadSimulatedData() {
  if (!isGitHubPages()) {
    return; // Kein Simulationsmodus, wenn nicht auf GitHub Pages
  }

  console.log("GitHub Pages erkannt – Simulationsdaten werden geladen.");

  try {
    const response = await fetch("sim.json");
    if (!response.ok)
      throw new Error("Fehler beim Abrufen der Simulationsdaten");

    const simData = await response.json();
    updateJSON(simData); // Aktualisiert die UI mit den Simulationsdaten
    // Demo only: the real device sends this snapshot through WebSocket.
    const configResponse = await fetch("config.json");
    if (!configResponse.ok) throw new Error("Could not load demo configuration");
    const demoConfig = await configResponse.json();
    const calibration = demoConfig.position?.calibration || [];
    window.dispatchEvent(new CustomEvent("webui:message", { detail: {
      type: "shutterPosition", enabled: !!demoConfig.position?.enable,
      notice: "", moving: -1, phase: 0, target: 0, remaining: 0, queue: [],
      channels: Array.from({length: MASK_BITS}, (_, i) => [
        !!demoConfig.jaro.ch_enable[i] && calibration[i]?.length === 6 && calibration[i].every(t => t > 0), -1
      ]),
      cal: {phase: 0, channel: 0, mark: 0, token: 0, elapsed: 0, times: []}
    }}));
  } catch (error) {
    console.error("Fehler beim Laden von sim.json:", error);
  }
}

function updateUIcallbackSelect(elementId, value) {
  const element = document.getElementById(elementId);
  if (element) {
    // Rufe toggleTimeInputs nur auf, wenn data-toggle="timeInputs" gesetzt ist
    if (element.dataset.toggle === "timeInputs") {
      toggleTimeInputs(element);
      toggleTimeInputsMinMax(element);
    }
    if (element.dataset.toggle === "ethType") toggleEthType(element);
  }
}

// Settings > Network > Ethernet: show the pins of the selected controller only.
function toggleEthType(select) {
  const lan8720 = select.value === "1";
  document.querySelectorAll(".eth-lan8720").forEach((el) => (el.style.display = lan8720 ? "" : "none"));
  document.querySelectorAll(".eth-w5500").forEach((el) => (el.style.display = lan8720 ? "none" : ""));
}

function toggleTimeInputsMinMax(selectElement) {
  const matches = selectElement.id.match(/\d+/g);
  const timerId = matches[matches.length - 1];
  const minMaxTimeSettings = document.getElementById(
    `timer${timerId}-minmaxtime-settings`
  );

  //  value: 0 == hide
  if (selectElement.value === "0") {
    minMaxTimeSettings.style.display = "none";
  }
  // otherwise show
  else {
    minMaxTimeSettings.style.display = "block";
  }
}

function toggleTimeInputs(selectElement) {
  toggleTimeInputsMinMax(selectElement);

  const matches = selectElement.id.match(/\d+/g);
  const timerId = matches[matches.length - 1];
  const timeInput = document.getElementById(`timeInput${timerId}`);
  const offsetInput = document.getElementById(`offsetInput${timerId}`);

  if (!timeInput || !offsetInput) {
    console.error("Eines der Elemente nicht gefunden!");
    return;
  }
  //  value:0 == fixed Time
  if (selectElement.value === "0") {
    timeInput.style.display = "block";
    offsetInput.style.display = "none";
  } else {
    timeInput.style.display = "none";
    offsetInput.style.display = "block";
  }
}

function autoRefreshLog() {
  // refresh log when tab10 is clicked
  document.querySelectorAll('a[data-tab="tab10"]').forEach(function (el) {
    el.addEventListener("click", function (e) {
      e.preventDefault();
      console.log("refresh log");
      sendData("refresh_log", "");
    });
  });
}
