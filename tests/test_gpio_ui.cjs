const fs = require('fs'), vm = require('vm'), assert = require('assert'), path = require('path');
const root = path.resolve(__dirname, '..'), nodes = new Map(), events = {}, docEvents = {}, sent = [];
class Node {
  constructor() { this.value = ''; this.textContent = ''; this.hidden = false; this.disabled = false; this.dataset = {}; this.listeners = {}; }
  addEventListener(name, callback) { this.listeners[name] = callback; }
  dispatchEvent(event) { this.listeners[event.type]?.(event); }
  click() { if (!this.disabled) this.listeners.click?.(); }
  querySelector() { return { focus() {} }; }
  scrollIntoView() {}
}
for (const [, id] of fs.readFileSync(path.join(root, 'web/html/12_settings.html'), 'utf8').matchAll(/id="([^"]+)"/g)) nodes.set(id, new Node());
nodes.set('cfg_lang', new Node());
nodes.get('cfg_lang').value = '0';
nodes.get('cfg_gpio_led_mode').value = '0';
nodes.get('p12_gpio_preset').value = 'custom';
const selector = new Node();
const observers = [];
const context = vm.createContext({
  console, ws: { readyState: 1 }, WebSocket: { OPEN: 1 }, Event: class { constructor(type) { this.type = type; } },
  MutationObserver: class { constructor(callback) { observers.push(callback); } observe() {} },
  sendData: (id, value) => sent.push({ id, value }),
  document: { getElementById: id => nodes.get(id), querySelector: () => selector, addEventListener: (name, callback) => docEvents[name] = callback },
  window: { addEventListener: (name, callback) => events[name] = callback },
});
vm.runInContext(fs.readFileSync(path.join(root, 'web/js/lang.js'), 'utf8'), context);
vm.runInContext(fs.readFileSync(path.join(root, 'web/js/gpio.js'), 'utf8'), context);
docEvents.DOMContentLoaded();
assert(nodes.get('p12_gpio_apply').disabled);
assert(nodes.get('p12_gpio_led_red_field').hidden);
assert(nodes.get('p12_gpio_led_primary_label').dataset.i18n === 'gpio_led_setup');
assert(nodes.get('p12_gpio_led_primary_label').textContent === 'Setup-Anzeige (GPIO)');
events['webui:connected']();
assert(sent.length === 0); // Initial settings arrive through the existing page refresh.
let message = { type: 'gpioSettings', available: true, preset: 'custom', values: { cfg_gpio_led_mode: 0, cfg_gpio_led_red: -1 } };
const update = () => events['webui:message']({ detail: message });
update();
const before = sent.length;
nodes.get('p12_gpio_preset').value = 'rf-gateway-433-v001';
nodes.get('p12_gpio_preset').dispatchEvent({ type: 'change' });
assert(sent.length === before); // Merely selecting a preset must never write configuration.
nodes.get('p12_gpio_apply').click();
assert.deepStrictEqual(sent.at(-1), { id: 'p12_gpio_apply', value: 'rf-gateway-433-v001' });
assert(sent.length === before + 1);
message = { ...message, preset: 'rf-gateway-433-v001', result: 'applied', values: { cfg_gpio_led_mode: 1, cfg_gpio_led_setup: 10, cfg_gpio_led_red: 43, cfg_eth_gpio_miso: 44 } };
update();
assert(!nodes.get('p12_gpio_led_red_field').hidden);
assert(nodes.get('p12_gpio_led_primary_label').dataset.i18n === 'gpio_led_ready');
assert(nodes.get('p12_gpio_led_primary_label').textContent === 'Betriebsbereit (GPIO)');
assert(nodes.get('cfg_gpio_led_setup').value === '10' && nodes.get('cfg_eth_gpio_miso').value === '44');
assert(nodes.get('p12_gpio_feedback').textContent.includes('Neustart'));
message = { ...message, preset: 'custom', result: undefined };
update();
assert(nodes.get('p12_gpio_preset').value === 'custom' && nodes.get('p12_gpio_apply').disabled);
const beforeNavigate = sent.length;
nodes.get('p12_gpio_open').click();
assert(selector.value === 'device' && nodes.get('p12_gpio_section').open);
assert(sent.length === beforeNavigate);
nodes.get('p12_operating_state').textContent = '6';
observers.forEach(callback => callback());
assert(nodes.get('p12_operating_status').textContent.includes('MQTT'));
nodes.get('cfg_lang').value = '1';
nodes.get('cfg_lang').dispatchEvent({ type: 'change' });
assert(nodes.get('p12_operating_status').textContent.startsWith('Not ready'));
assert(nodes.get('p12_gpio_led_primary_label').textContent === 'Ready (GPIO)');
nodes.get('cfg_gpio_led_mode').value = '0';
nodes.get('cfg_gpio_led_mode').dispatchEvent({ type: 'change' });
assert(nodes.get('p12_gpio_led_primary_label').dataset.i18n === 'gpio_led_setup');
assert(nodes.get('p12_gpio_led_primary_label').textContent === 'Setup indication (GPIO)');
context.ws.readyState = 3;
events['webui:disconnected']();
assert(nodes.get('p12_gpio_apply').disabled);
context.ws.readyState = 1;
events['webui:connected']();
assert(sent.at(-1).id === 'p12_gpio_apply'); // Reconnect needs no extra request.
message = { ...message, available: false };
update();
assert(nodes.get('p12_gpio_gateway').disabled);
console.log('PASS: actual GPIO UI, explicit single-command apply, MCU gating, local navigation, LED visibility, translation and reconnect.');
