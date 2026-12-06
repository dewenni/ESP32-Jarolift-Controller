// Counts must match the firmware arrays (config.jaro.ch_*, grp_*, config.timer).
export const CHANNELS = range(16);
export const GROUPS = range(6);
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

// 16-character bitmask input; clicking it opens the channel picker (bitmask_dialog).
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
      pattern="[01]{1,16}"
      placeholder="Enter Bit-Mask (0 and 1 only, 16 chars)"
      maxlength="16"
    />
  );
}
