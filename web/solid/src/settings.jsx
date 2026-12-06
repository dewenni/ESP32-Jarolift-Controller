import { For } from "solid-js";
import { BitmaskInput, CALIBRATION_POINTS, CHANNELS, GROUPS, MaskHelpButton } from "./shared.jsx";

// Settings > Device > Shutters: name, learn/unlearn and enable switch per channel.
// The name is mirrored by data-sync into the control card, the bitmask dialog and
// the service shutter selection.
export function ChannelSettings() {
  return (
    <For each={CHANNELS}>
      {(i) => (
        <div class="row">
          <label for={`cfg_jaro_ch_name_${i}`} data-i18n={`${i18nKey("channel")}++ ${i + 1}`}></label>
          <input
            name={`shutter${i + 1}`}
            type="text"
            id={`cfg_jaro_ch_name_${i}`}
            data-sync={`p01_jaro_ch_name_${i}, bitmask_dialog_ch_${i}, p04_shutter_name_${i}`}
            placeholder="name"
          />
          <div>
            <button id={`p12_unlearn_${i}`} data-i18n={i18nKey("unlearn")}></button>
          </div>
          <div>
            <button id={`p12_learn_${i}`} data-i18n={i18nKey("learn")}></button>
          </div>
          <div>
            <input type="checkbox" role="switch" hideOpt={`CH${i + 1}`} id={`cfg_jaro_ch_enable_${i}`} />
          </div>
        </div>
      )}
    </For>
  );
}

// Settings > Device > Groups: enable switch, name and channel bitmask per group.
export function GroupSettings() {
  return (
    <>
      <For each={GROUPS}>
        {(i) => (
          <>
            {i > 0 && <hr />}
            <div class="section-header">
              <label for={`cfg_jaro_grp_enable_${i}`} data-i18n={`${i18nKey("group")}++ ${i + 1}`}></label>
              <div class="switch-container">
                <input name={`grp${i}_enable`} type="checkbox" role="switch" hideOpt={`GRP${i}`} id={`cfg_jaro_grp_enable_${i}`} />
              </div>
            </div>
            <br />
            <div class="details-container">
              <div>
                <label for={`cfg_jaro_grp_name_${i}`} data-i18n={i18nKey("name")}></label>
                <input
                  name={`name_grp_${i}`}
                  type="text"
                  id={`cfg_jaro_grp_name_${i}`}
                  data-sync={`p02_jaro_grp_name_${i}`}
                  placeholder="name"
                />
              </div>
              <div>
                <div class="label-with-button">
                  <label for={`cfg_jaro_grp_mask_${i}`} data-i18n={i18nKey("mask")}></label>
                  <MaskHelpButton />
                </div>
                <BitmaskInput name={`mask_grp_${i}`} id={`cfg_jaro_grp_mask_${i}`} />
              </div>
            </div>
          </>
        )}
      </For>
      <br />
    </>
  );
}

// Channel picker for every bitmask input (user.js: setupBitmaskDialog).
export function BitmaskDialogChannels() {
  return (
    <For each={CHANNELS}>
      {(i) => (
        <div class={`leftright CH${i + 1}`}>
          <label for={`channel-${i}`} id={`bitmask_dialog_ch_${i}`}>
            {" "}
          </label>
          <input type="checkbox" id={`channel-${i}`} data-bit={i} />
        </div>
      )}
    </For>
  );
}

// Shutter selection on the service page.
export function ServiceShutterOptions() {
  return (
    <For each={CHANNELS}>
      {(i) => <option class={`CH${i + 1}`} value={i} id={`p04_shutter_name_${i}`}></option>}
    </For>
  );
}

// Hidden targets for config.json position.calibration[channel][point], required
// by EspWebUI's configuration-to-DOM loader.
export function CalibrationFields() {
  return (
    <For each={CHANNELS}>
      {(ch) => (
        <For each={CALIBRATION_POINTS}>
          {(point) => <input type="hidden" id={`cfg_position_calibration_${ch}_${point}`} />}
        </For>
      )}
    </For>
  );
}
