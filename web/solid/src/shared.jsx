// Counts must match include/config.h (MAX_SHUTTERS, MAX_REMOTES, REMOTE_CHANNELS,
// MAX_GROUPS, MAX_TIMERS). A shutter is one channel of one remote.
export const SHUTTERS = range(32);
export const REMOTES = range(12);
export const REMOTE_CHANNELS = range(16);
export const GROUPS = range(12);
export const TIMERS = range(6);
export const CALIBRATION_POINTS = range(6);

export function range(count) {
  return Array.from({ length: count }, (_, i) => i);
}

// data-i18n keys are passed through the global i18nKey() (web/js/lang.js) as
// literals, so EspWebUI's checkText.py can verify them during the build.

// Shutter selection of a group or timer: the names of the selected shutters and
// a button that opens the shutter picker (bitmask_dialog, user.js). The hidden
// input keeps the config value (bit 0 = shutter 1) for EspWebUI's updateUI();
// the firmware splits it into one telegram per remote. type="button" keeps the
// button from submitting the timer form; data-ui-local keeps EspWebUI from
// sending its click to the firmware.
export function ShutterSelection(props) {
  return (
    <div class="shutter-selection">
      <input type="hidden" class="bitmask-input" data-type="bin" data-length={SHUTTERS.length} name={props.name} id={props.id} />
      <div class="shutter-chips"></div>
      <button
        type="button"
        data-ui-local
        onClick={() => openShutterPicker(props.id)}
        data-i18n={i18nKey("select_shutters")}></button>
    </div>
  );
}
