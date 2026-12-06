import { For } from "solid-js";
import {
  BitmaskInput,
  CALIBRATION_POINTS,
  GROUPS,
  MaskHelpButton,
  REMOTE_CHANNELS,
  REMOTES,
  SHUTTERS,
} from "./shared.jsx";

const remoteOptionId = (shutter, remote) => `p12_ch_${shutter}_remote_${remote}`;

// Settings > Device > Remotes: name, 24-bit base serial and device counter per
// emulated remote. The name is mirrored by data-sync into the remote selection
// of every shutter row. Serial and counter are locked until "Edit" is pressed.
export function RemoteSettings() {
  return (
    <For each={REMOTES}>
      {(r) => (
        <div class="jarolift-remote">
          <div class="settings-field settings-field--medium">
            <label for={`cfg_jaro_remote_${r}_name`} data-i18n={`${i18nKey("remote")}++ ${r + 1}`}></label>
            <input
              name={`remote${r + 1}`}
              type="text"
              id={`cfg_jaro_remote_${r}_name`}
              data-sync={SHUTTERS.map((s) => remoteOptionId(s, r)).join(",")}
              maxlength="31"
              placeholder="name"
            />
          </div>
          <LockedField labelKey={i18nKey("serial_nr")} id={`cfg_jaro_remote_${r}_serial`}>
            <input
              name={`serial${r + 1}`}
              type="text"
              data-type="hex"
              data-length="6"
              id={`cfg_jaro_remote_${r}_serial`}
              pattern="[0-9a-fA-F]{1,6}"
              title="Enter up to 6 HEX digits"
              onBlur={(event) => /^[0-9a-fA-F]{1,6}$/.test(event.currentTarget.value) && formatHex(event.currentTarget)}
              disabled
            />
          </LockedField>
          <LockedField labelKey={i18nKey("device_counter")} id={`p12_jaro_devcnt_${r}`}>
            <input name={`devcnt${r + 1}`} type="number" min="0" max="65535" id={`p12_jaro_devcnt_${r}`} disabled />
          </LockedField>
        </div>
      )}
    </For>
  );
}

// Input that stays disabled until its Edit button is pressed (EspWebUI toggleEdit).
function LockedField(props) {
  return (
    <div class="settings-field">
      <label for={props.id} data-i18n={props.labelKey}></label>
      <div class="jarolift-locked">
        {props.children}
        <button type="button" data-ui-local onClick={(event) => toggleEdit(event.currentTarget, props.id)}>
          Edit
        </button>
      </div>
    </div>
  );
}

// Settings > Device > Shutters: name, remote, remote channel, learn/unlearn and
// enable switch per shutter. The name is mirrored by data-sync into the control
// card, the bitmask dialog and the service shutter selection.
export function ChannelSettings() {
  return (
    <For each={SHUTTERS}>
      {(i) => (
        <div class="row jarolift-shutter">
          <label for={`cfg_jaro_ch_name_${i}`} data-i18n={`${i18nKey("shutter")}++ ${i + 1}`}></label>
          <input
            name={`shutter${i + 1}`}
            type="text"
            id={`cfg_jaro_ch_name_${i}`}
            data-sync={`p01_jaro_ch_name_${i}, bitmask_dialog_ch_${i}, p04_shutter_name_${i}`}
            placeholder="name"
          />
          <select id={`cfg_jaro_ch_remote_${i}`} name={`shutter${i + 1}_remote`} aria-label={`remote ${i + 1}`}>
            <For each={REMOTES}>
              {(r) => (
                <option value={r} id={remoteOptionId(i, r)}>
                  {`Remote ${r + 1}`}
                </option>
              )}
            </For>
          </select>
          <select id={`cfg_jaro_ch_channel_${i}`} name={`shutter${i + 1}_channel`} aria-label={`channel ${i + 1}`}>
            <For each={REMOTE_CHANNELS}>{(c) => <option value={c}>{`${c + 1}`}</option>}</For>
          </select>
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

// Shutter picker for every bitmask input (user.js: setupBitmaskDialog).
export function BitmaskDialogChannels() {
  return (
    <For each={SHUTTERS}>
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
    <For each={SHUTTERS}>
      {(i) => <option class={`CH${i + 1}`} value={i} id={`p04_shutter_name_${i}`}></option>}
    </For>
  );
}

// Hidden targets for config.json position.calibration[channel][point], required
// by EspWebUI's configuration-to-DOM loader.
export function CalibrationFields() {
  return (
    <For each={SHUTTERS}>
      {(ch) => (
        <For each={CALIBRATION_POINTS}>
          {(point) => <input type="hidden" id={`cfg_position_calibration_${ch}_${point}`} />}
        </For>
      )}
    </For>
  );
}
