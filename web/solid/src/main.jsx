import { render } from "solid-js/web";
import { ChannelCards, GroupCards } from "./control.jsx";
import { TimerCards } from "./timer.jsx";
import {
  BitmaskDialogChannels,
  CalibrationFields,
  ChannelSettings,
  GroupSettings,
  RemoteSettings,
  ServiceShutterOptions,
} from "./settings.jsx";

// The repeated parts of the pages are rendered here, the rest stays static HTML
// in web/html. This runs while the deferred user.js executes, i.e. before
// DOMContentLoaded: EspWebUI (lib_doc.js) then binds its generic event listeners,
// data-sync and switch visibility, and loads config.json into these elements as
// if they were written in the HTML. render() appends to the mount element.
const mounts = {
  p01_channel_grid: ChannelCards,
  p02_group_grid: GroupCards,
  "timers-container": TimerCards,
  p04_selected_shutter: ServiceShutterOptions,
  p12_remote_settings: RemoteSettings,
  p12_channel_settings: ChannelSettings,
  p12_group_settings: GroupSettings,
  bitmask_dialog_channels: BitmaskDialogChannels,
  p12_position_calibration: CalibrationFields,
};

for (const [id, Component] of Object.entries(mounts)) {
  const element = document.getElementById(id);
  if (element) render(() => <Component />, element);
  else console.error("component mount point not found:", id);
}
