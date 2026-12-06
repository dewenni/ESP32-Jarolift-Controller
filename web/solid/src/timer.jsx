import { For } from "solid-js";
import { BitmaskInput, MaskHelpButton, TIMERS } from "./shared.jsx";

const WEEKDAYS = [
  ["monday", i18nKey("day_mo")],
  ["tuesday", i18nKey("day_tu")],
  ["wednesday", i18nKey("day_we")],
  ["thursday", i18nKey("day_th")],
  ["friday", i18nKey("day_fr")],
  ["saturday", i18nKey("day_sa")],
  ["sunday", i18nKey("day_su")],
];

// IDs follow config.json (cfg_timer_<n>_<field>), so EspWebUI's updateUI()
// fills them and the generic listeners send changes to the firmware.
function TimerCard(props) {
  const n = props.index;
  const id = (field) => `cfg_timer_${n}_${field}`;
  return (
    <article class="jarolift-timer">
      <div class="dash-main">
        <div class="dash-header">Timer {n + 1}</div>
        <div class="section-header">
          <label for={id("enable")} data-i18n={i18nKey("activate")}></label>
          <div class="switch-container">
            <input name={`timer${n}_enable`} type="checkbox" role="switch" hideOpt={`OPT_TIMER${n}`} id={id("enable")} />
          </div>
        </div>
        <br />
        <form id={`timerForm${n}`} class={`OPT_TIMER${n}`}>
          <fieldset>
            <label for={id("type")} data-i18n={i18nKey("timer_type")}></label>
            <select
              id={id("type")}
              name={`timeType${n}`}
              data-toggle="timeInputs"
              onChange={(event) => toggleTimeInputs(event.currentTarget)}>
              <option value="0" data-i18n={i18nKey("time")}></option>
              <option value="1" data-i18n={i18nKey("sunrise")}></option>
              <option value="2" data-i18n={i18nKey("sundown")}></option>
            </select>

            <div class="time-input" id={`timeInput${n}`}>
              <label for={id("time_value")} data-i18n={i18nKey("time_HH_MM")}></label>
              <input type="time" id={id("time_value")} name={`timeValue${n}`} />
            </div>

            <div class="time-input" id={`offsetInput${n}`} style="display: none">
              <label for={id("offset_value")} data-i18n={i18nKey("offset_desc")}></label>
              <input type="number" id={id("offset_value")} name={`offsetValue${n}`} placeholder="0" step="1" />
            </div>

            {/* min/max time settings for sunrise/sundown */}
            <div id={`timer${n}-minmaxtime-settings`} style="display: none">
              <div class="minmaxtime-switch">
                <input
                  data-toggle="timeInputs"
                  name={`timer${n}_use_min_time`}
                  type="checkbox"
                  role="switch"
                  hideOpt={`OPT_MINTIME${n}`}
                  id={id("use_min_time")}
                />
                <label for={id("use_min_time")} data-i18n={i18nKey("use_min_time")}></label>
              </div>
              <div class={`time-input OPT_MINTIME${n}`} id={`minTimeInput${n}`}>
                <input type="time" id={id("min_time_value")} name={`minTimeValue${n}`} />
              </div>

              <div class="minmaxtime-switch">
                <input
                  data-toggle="timeInputs"
                  name={`timer${n}_use_max_time`}
                  type="checkbox"
                  role="switch"
                  hideOpt={`OPT_MAXTIME${n}`}
                  id={id("use_max_time")}
                />
                <label for={id("use_max_time")} data-i18n={i18nKey("use_max_time")}></label>
              </div>
              <div class={`time-input OPT_MAXTIME${n}`} id={`maxTimeInput${n}`}>
                <input type="time" id={id("max_time_value")} name={`maxTimeValue${n}`} />
              </div>
            </div>

            <label for={id("cmd")} data-i18n={i18nKey("command")}></label>
            <select id={id("cmd")} name={`command${n}`}>
              <option value="0" data-i18n={i18nKey("cmd_up")}></option>
              <option value="1" data-i18n={i18nKey("cmd_down")}></option>
              <option value="2" data-i18n={i18nKey("cmd_shade")}></option>
            </select>

            <label data-i18n={i18nKey("weekdays")}></label>
            <div class="timer-weekdays">
              <For each={WEEKDAYS}>
                {([day, key]) => (
                  <>
                    {day === "saturday" && <br />}
                    <div>
                      <input type="checkbox" id={id(day)} name={`days${n}`} />
                      <label for={id(day)} data-i18n={key}></label>
                    </div>
                  </>
                )}
              </For>
            </div>

            <div>
              <div class="leftright">
                <label for={id("grp_mask")} data-i18n={i18nKey("mask")}></label>
                <MaskHelpButton />
              </div>
              <BitmaskInput name={`mask_timer${n}`} id={id("grp_mask")} />
            </div>
            <br />
          </fieldset>
        </form>
      </div>
    </article>
  );
}

export function TimerCards() {
  return <For each={TIMERS}>{(i) => <TimerCard index={i} />}</For>;
}
