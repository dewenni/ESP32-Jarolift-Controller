// Board presets use one existing WebSocket command; selection/navigation stays local.
document.addEventListener("DOMContentLoaded", () => {
  const $ = id => document.getElementById(id);
  const preset = $("p12_gpio_preset");
  const apply = $("p12_gpio_apply");
  const mode = $("cfg_gpio_led_mode");
  const feedback = $("p12_gpio_feedback");
  const state = $("p12_operating_state");
  const language = $("cfg_lang");
  let available = false;
  let result = "";
  const online = () => typeof ws !== "undefined" && ws?.readyState === WebSocket.OPEN;
  const text = key => user_translations[key][language.value === "1" ? "en" : "de"];
  function render() {
    $("p12_gpio_gateway").disabled = !available;
    apply.disabled = !online() || !available || preset.value === "custom";
    $("p12_gpio_led_red_field").hidden = mode.value !== "1";
    const primaryLabel = $("p12_gpio_led_primary_label");
    const primaryLabelKey = mode.value === "1" ? "gpio_led_ready" : "gpio_led_setup";
    primaryLabel.dataset.i18n = primaryLabelKey;
    primaryLabel.textContent = mode.value === "1" ? text("gpio_led_ready") : text("gpio_led_setup");
    feedback.hidden = !result;
    if (result) feedback.textContent = result === "applied" ? text("gpio_applied") : text("gpio_rejected");
    const messages = [text("gpio_ready"), text("gpio_setup"), text("gpio_radio_error"), text("gpio_keys_error"), text("gpio_serial_error"), text("gpio_network_error"), text("gpio_mqtt_error")];
    $("p12_operating_status").textContent = state.textContent.trim() ? messages[Number(state.textContent)] || "" : "";
  }
  preset.addEventListener("change", () => { result = ""; render(); });
  mode.addEventListener("change", render);
  language.addEventListener("change", render);
  new MutationObserver(render).observe(state, { childList: true, characterData: true, subtree: true });
  apply.addEventListener("click", () => {
    if (apply.disabled) return;
    sendData("p12_gpio_apply", preset.value);
    apply.disabled = true;
  });
  window.addEventListener("webui:connected", render);
  window.addEventListener("webui:disconnected", () => { available = false; result = ""; render(); });
  window.addEventListener("webui:message", event => {
    const message = event.detail;
    if (message.type !== "gpioSettings") return;
    available = message.available;
    preset.value = message.preset;
    Object.entries(message.values).forEach(([id, value]) => { if ($(id)) $(id).value = String(value); });
    if (message.result) result = message.result;
    render();
  });
  $("p12_gpio_open").addEventListener("click", () => {
    const selector = document.querySelector("[data-settings-select]");
    selector.value = "device";
    selector.dispatchEvent(new Event("change"));
    $("p12_gpio_section").open = true;
    $("p12_gpio_section").querySelector("summary").focus();
    $("p12_gpio_section").scrollIntoView({ block: "start" });
  });
  render();
});
