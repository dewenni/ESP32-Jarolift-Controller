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

// Hint button next to bitmask inputs (opens p12_bitmask_dialog). type="button"
// keeps it from submitting the timer form; data-ui-local keeps EspWebUI from
// sending a click without element ID to the firmware.
export function MaskHelpButton() {
  return (
    <button
      type="button"
      data-ui-local
      onClick={(event) => openGrpMaskHelp(event.currentTarget)}
      class="i_help"
      style="height: 20px; background-color: transparent; border: none;"></button>
  );
}

// Shutter bitmask input (bit 0 = shutter 1); clicking it opens the shutter picker
// (bitmask_dialog).
export function BitmaskInput(props) {
  return (
    <input
      class="bitmask-input"
      name={props.name}
      type="text"
      data-type="bin"
      id={props.id}
      onInput={(event) => validateBin(event.currentTarget)}
      onBlur={(event) => formatBin(event.currentTarget)}
      data-length={SHUTTERS.length}
      pattern={`[01]{1,${SHUTTERS.length}}`}
      placeholder={`Enter Bit-Mask (0 and 1 only, ${SHUTTERS.length} chars)`}
      maxlength={SHUTTERS.length}
    />
  );
}
