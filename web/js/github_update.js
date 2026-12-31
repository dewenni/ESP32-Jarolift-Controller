// GitHub OTA reuses the existing commands and WebSocket targets.
document.addEventListener('DOMContentLoaded', () => {
  const state = document.getElementById('p11_git_state');
  const progress = document.getElementById('p11_git_progress');
  const release = document.getElementById('p00_dialog_git_version');
  const installed = document.getElementById('p00_dialog_version');
  const check = document.getElementById('p11_check_git_btn');
  const install = document.getElementById('p00_update_btn');
  const action = document.getElementById('p00_update_btn_hide');
  const bar = document.getElementById('github_progress_bar');
  const feedback = document.getElementById('p11_git_feedback');
  const localForm = document.getElementById('ota_upload_form');
  const language = () => document.documentElement.lang === 'de' ? 'de' : 'en';
  const t = key => user_translations[key][language()];
  // EspWebUI submits the file. Guard both entry points during that upload.
  let uploading = false;
  const messages = {
    idle: user_translations.info_git_idle,
    checking: user_translations.info_git_checking,
    ready: user_translations.info_git_ready,
    current: user_translations.info_git_current,
    error: user_translations.info_git_error,
    noasset: user_translations.info_git_noasset,
    updating: user_translations.info_git_updating,
    done: user_translations.info_git_done,
    failed: user_translations.info_git_failed,
    offline: user_translations.info_git_offline,
  };
  const render = () => {
    const mode = state.textContent.trim();
    const order = compareReleaseVersions(release.textContent, installed.textContent);
    const busy = uploading || mode === 'checking' || mode === 'updating';
    if (mode === 'error') release.removeAttribute('href');
    check.disabled = isGitHubPages() || busy || mode === 'done' || mode === 'offline';
    localForm.inert = isGitHubPages() || busy || mode === 'done';
    check.setAttribute('aria-busy', mode === 'checking' ? 'true' : 'false');
    action.style.display = mode === 'ready' ? '' : 'none';
    install.disabled = busy || isGitHubPages() || mode !== 'ready' || !installed.textContent.trim();
    install.textContent = `${t(order === -1 ? 'info_git_downgrade' : 'info_git_install')} ${release.textContent}`;
    let message = messages[mode] || messages.idle;
    if (mode === 'ready') message = order === -1 ? user_translations.info_git_older : order === 1 ? user_translations.info_git_newer : messages.ready;
    feedback.textContent = message[language()] + (mode === 'updating' ? `: ${progress.textContent}%` : '');
    bar.hidden = mode !== 'updating' && mode !== 'done';
    bar.value = Number(progress.textContent) || 0;
  };
  localForm.addEventListener('submit', event => {
    if (localForm.inert || !document.getElementById('ota_file_input').files.length) {
      event.preventDefault();
      event.stopImmediatePropagation();
      return;
    }
    uploading = true;
    render();
  }, true);
  const completed = new MutationObserver(() => {
    uploading = false;
    render();
  });
  for (const id of ['ota_update_failed_dialog', 'ota_update_done_dialog']) {
    completed.observe(document.getElementById(id), { attributes: true, attributeFilter: ['open'] });
  }
  const observer = new MutationObserver(render);
  [state, progress, release, installed].forEach(element => observer.observe(element, { childList: true, characterData: true, subtree: true }));
  check.addEventListener('click', () => {
    if (check.disabled) return;
    state.textContent = 'checking';
    release.textContent = '—';
    release.removeAttribute('href');
    progress.textContent = '0';
    render();
    sendData('check_git_version', '');
  });
  install.addEventListener('click', () => {
    if (install.disabled || state.textContent.trim() !== 'ready') return;
    const older = compareReleaseVersions(release.textContent, installed.textContent) === -1;
    if (!window.confirm(`${release.textContent}\n\n${t(older ? 'info_git_confirm_older' : 'info_git_confirm')}`)) return;
    state.textContent = 'updating';
    progress.textContent = '0';
    render();
    sendData('p00_update_btn', true);
  });
  observer.observe(document.documentElement, { attributes: true, attributeFilter: ['lang'] });
  window.addEventListener('webui:connected', () => { state.textContent = 'idle'; release.textContent = '—'; release.removeAttribute('href'); render(); });
  window.addEventListener('webui:disconnected', () => { uploading = false; state.textContent = 'offline'; render(); });
  render();
});
