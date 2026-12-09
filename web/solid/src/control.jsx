import { For } from "solid-js";
import { GROUPS, SHUTTERS } from "./shared.jsx";

const COMMANDS = [
  { id: "up", label: "Up" },
  { id: "stop", label: "Stop" },
  { id: "down", label: "Down" },
  { id: "shade", label: "Shade" },
];

// One remote-control card. The firmware evaluates the button IDs
// (p01_up_<n>, p02_shade_<n>, ...) in webUIcallback.cpp.
function CommandCard(props) {
  return (
    <article class={`dash ${props.visibilityClass}`}>
      <div class="dash-main">
        <div class="dash-header" id={props.nameId}>
          {props.label}
        </div>
        <div class="dash-content">
          <For each={COMMANDS}>
            {(cmd) => (
              <button
                id={`${props.page}_${cmd.id}_${props.index}`}
                class={`svgbtn i_${cmd.id}`}
                aria-label={cmd.label}></button>
            )}
          </For>
        </div>
      </div>
    </article>
  );
}

// Page "Channels": one card per shutter. Names are synchronized from
// cfg_jaro_ch_name_<n> (data-sync), visibility via class CH<n+1> from the switch
// cfg_jaro_ch_enable_<n>.
export function ChannelCards() {
  return (
    <For each={SHUTTERS}>
      {(i) => (
        <CommandCard
          page="p01"
          index={i}
          visibilityClass={`CH${i + 1}`}
          nameId={`p01_jaro_ch_name_${i}`}
          label={`shutter ${i + 1}`}
        />
      )}
    </For>
  );
}

// Page "Groups": visibility via class GRP<n> from cfg_jaro_grp_enable_<n>.
export function GroupCards() {
  return (
    <For each={GROUPS}>
      {(i) => (
        <CommandCard
          page="p02"
          index={i}
          visibilityClass={`GRP${i}`}
          nameId={`p02_jaro_grp_name_${i}`}
          label={`group ${i + 1}`}
        />
      )}
    </For>
  );
}
