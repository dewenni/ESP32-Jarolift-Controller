// Keep one entry per burst. Compare ESP timestamps so network delays do not split repeats.
function addRadioFrame(history, frame) {
  const previous = history[0];
  const repeated = previous && previous.serial === frame.serial && previous.mask === frame.mask &&
    previous.button === frame.button && ((frame.ms - previous.ms) >>> 0) < 300;
  if (repeated) {
    previous.ms = frame.ms;
    ++previous.frames;
    // Keep timing, pulse trace and RSSI from the same representative frame.
    if (frame.rssi != null && (previous.rssi == null || frame.rssi > previous.rssi)) {
      Object.assign(previous, frame);
    }
  } else {
    history.unshift({ ...frame, time: frame.time ?? new Date().toISOString(), frames: 1 });
    if (history.length > 128) history.pop();
  }
}

// The displayed log and the plain-text clipboard share the same fields.
function radioLogFields(frame) {
  const hex = (n, width) => '0x' + n.toString(16).padStart(width, '0').toUpperCase();
  const button = n => ({ 2: 'DOWN', 4: 'STOP', 8: 'UP', 3: 'SHADE' }[n] || hex(n, 1));
  const bits = frame.mask.toString(2).padStart(16, '0');
  return [
    new Date(frame.time).toTimeString().slice(0, 8),
    hex(frame.serial, 8), button(frame.button), bits.slice(0, 8) + ' ' + bits.slice(8),
    frame.rssi == null ? '—' : frame.rssi + ' dBm', '×' + frame.frames,
  ];
}

function initRadioDiagnostics() {
  const get = id => document.getElementById(id);
  const demo = isGitHubPages();
  const connected = () => typeof ws !== 'undefined' && ws?.readyState === WebSocket.OPEN;
  const text = entry => entry[document.documentElement.lang === 'de' ? 'de' : 'en'];
  const history = [];
  const record = get('p10_rx_record'), list = get('rx_log');
  const feedback = get('rx_feedback'), manual = get('rx_text');
  const copy = get('rx_copy'), save = get('rx_export'), clear = get('rx_clear');
  let feedbackText;
  let selected, timeout;
  let active = false, pending = false, status = user_translations.rx_idle;

  function renderStatus() {
    record.disabled = demo || pending || !connected();
    record.classList.toggle('recording', active);
    get('rx_status').textContent = text(demo ? user_translations.rx_demo :
      !connected() ? user_translations.ui_disconnected : status);
  }

  function showFeedback(entry) {
    feedbackText = entry;
    feedback.hidden = !entry;
    feedback.textContent = entry ? text(entry) : '';
  }

  function render() {
    if (!history.includes(selected)) selected = null;
    const frame = selected || history[0];
    const fields = frame && radioLogFields(frame);
    get('rx_detail').hidden = !frame;
    get('rx_live').hidden = !selected;
    copy.disabled = save.disabled = clear.disabled = !frame;
    get('rx_serial').textContent = fields?.[1] ?? '—';
    get('rx_command').textContent = fields?.[2] ?? '—';
    get('rx_mask').textContent = fields?.[3] ?? '—';
    get('rx_hex').textContent = frame ? '0x' + frame.mask.toString(16).padStart(4, '0').toUpperCase() : '';
    get('rx_power').textContent = fields?.[4] ?? '—';
    get('rx_meter').hidden = frame?.rssi == null;
    if (frame?.rssi != null) get('rx_meter').value = frame.rssi;
    if (!frame) return;

    const current = list.querySelector('[aria-pressed="true"]');
    current?.setAttribute('aria-pressed', 'false');
    list.children[history.indexOf(frame)].setAttribute('aria-pressed', 'true');
    const widths = frame.fixedUs;
    const total = widths.reduce((a, b) => a + b, 0);
    let elapsed = 0, path = 'M0 15';
    widths.forEach((us, i) => {
      elapsed += us;
      path += 'H' + Math.round(1000 * elapsed / total);
      if (i + 1 < widths.length) path += i % 2 ? 'V15' : 'V85';
    });
    get('rx_trace_name').textContent = text(user_translations.rx_trace);
    get('rx_path').setAttribute('d', path);
    get('rx_duration').textContent = (total / 1000).toFixed(2) + ' ms';
    get('rx_timing').textContent = [
      frame.bits + ' Bit', 'Sync ' + frame.syncUs + ' µs',
      text(user_translations.rx_short) + ' ' + frame.shortUs + ' µs',
      text(user_translations.rx_long) + ' ' + frame.longUs + ' µs',
      text(user_translations.rx_frames) + ' ' + frame.frames,
    ].join(' · ');
  }

  function receive(frame) {
    const previous = history[0];
    addRadioFrame(history, frame);
    const latest = history[0];
    if (latest !== previous) {
      // Preserve focus and the selected row when a new burst arrives.
      const row = document.createElement('button');
      row.type = 'button';
      row.dataset.uiLocal = '';
      row.addEventListener('click', () => {
        selected = latest === history[0] || latest === selected ? null : latest;
        render();
      });
      const follow = list.scrollTop === 0;
      list.prepend(row);
      if (list.childElementCount > history.length) list.lastElementChild.remove();
      if (follow) list.scrollTop = 0;
    }
    const row = list.firstElementChild;
    row.replaceChildren(...radioLogFields(latest).map(value => {
      const field = document.createElement('span');
      field.textContent = value;
      return field;
    }));
    if (manual.hidden) showFeedback(null);
    render();
  }

  function stop(reason = user_translations.rx_idle, notify = true) {
    clearTimeout(timeout);
    if (notify && (pending || active) && connected()) sendData('radio_diagnostics', 'stop');
    active = pending = false;
    status = reason;
    renderStatus();
  }
  record.addEventListener('click', () => {
    if (record.disabled) return;
    if (active) return stop();
    pending = true;
    status = user_translations.rx_waiting;
    renderStatus();
    timeout = setTimeout(() => stop(user_translations.rx_error), 4000);
    sendData('radio_diagnostics', 'start');
  });
  window.addEventListener('webui:message', ({ detail }) => {
    if (detail.type === 'radioStatus' && (pending || active)) {
      if (!detail.ready) return stop(user_translations.rx_unavailable, false);
      if (!detail.recording) return stop(pending ? user_translations.rx_busy : user_translations.rx_idle, false);
      clearTimeout(timeout);
      pending = false;
      active = true;
      status = user_translations.rx_recording;
      timeout = setTimeout(() => stop(), detail.duration);
      renderStatus();
    } else if (active && detail.type === 'radioFrame') {
      receive(detail);
    }
  });
  window.addEventListener('webui:disconnected', () => stop(user_translations.rx_idle, false));
  window.addEventListener('webui:connected', renderStatus);
  window.addEventListener('pagehide', () => stop());
  if (demo) window.addEventListener('radio:example', ({ detail }) => {
    for (const example of detail || []) receive(example);
  });
  get('rx_live').addEventListener('click', () => {
    selected = null;
    list.scrollTop = 0;
    render();
  });
  clear.addEventListener('click', () => {
    history.length = 0;
    list.replaceChildren();
    manual.hidden = true;
    manual.value = '';
    showFeedback(user_translations.rx_empty);
    render();
  });
  copy.addEventListener('click', async () => {
    const log = history.map(item => radioLogFields(item).join('  ')).join('\n');
    let copied = false;
    try {
      if (navigator.clipboard?.writeText) {
        await navigator.clipboard.writeText(log);
        copied = true;
      }
    } catch { /* Clipboard permission denied. Offer selection below. */ }
    if (!history.length) return;
    if (!copied) {
      // Local HTTP often lacks navigator.clipboard. Leave text selected if
      // the browser also blocks the legacy copy command.
      manual.value = log;
      manual.hidden = false;
      manual.focus({ preventScroll: true });
      manual.select();
      try { copied = document.execCommand('copy'); } catch { /* manual copy */ }
    }
    manual.hidden = copied;
    if (copied) {
      manual.value = '';
      copy.focus({ preventScroll: true });
    }
    showFeedback(copied ? user_translations.rx_copied : user_translations.rx_manual);
  });
  save.addEventListener('click', () => {
    const data = JSON.stringify({ demo, captures: history }, null, 2);
    const link = document.createElement('a');
    link.href = URL.createObjectURL(new Blob([data], { type: 'application/json' }));
    link.download = 'jarolift-radio.json';
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 1000);
  });
  new MutationObserver(() => { renderStatus(); showFeedback(feedbackText); render(); })
    .observe(document.documentElement, { attributes: true, attributeFilter: ['lang'] });
  showFeedback(user_translations.rx_empty);
  renderStatus();
  return stop;
}
