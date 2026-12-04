"""Compile the real timer implementation against a controllable sun event."""
from pathlib import Path
import argparse
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
HEADERS = {
    "Arduino.h": """#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <ctime>
using std::max;
using std::min;
""",
    "Dusk2Dawn.h": """#pragma once
extern int testSunEventMinutes;
class Dusk2Dawn {
public:
  Dusk2Dawn(float, float, float) {}
  int sunrise(int, int, int, int) { return testSunEventMinutes; }
  int sunset(int, int, int, int) { return testSunEventMinutes; }
};
""",
    "config.h": """#pragma once
#include <cstdint>
struct s_cfg_timer {
  bool enable; uint8_t type; char time_value[6]; int16_t offset_value; uint8_t cmd;
  bool monday, tuesday, wednesday, thursday, friday, saturday, sunday;
  uint16_t grp_mask; bool use_min_time; char min_time_value[6];
  bool use_max_time; char max_time_value[6];
};
struct s_cfg_geo { float latitude, longitude; };
struct Config { s_cfg_timer timer[6]; s_cfg_geo geo; };
extern Config config;
""",
    "jarolift.h": """#pragma once
#include <cstdint>
enum JaroCommand { CMD_GRP_UP, CMD_GRP_DOWN, CMD_GRP_SHADE };
void jaroCmd(JaroCommand command, uint16_t mask);
""",
    "message.h": "#pragma once\n#define ESP_LOGI(...) ((void)0)\n",
}

MAIN = r'''#include <timer.h>
#include <config.h>
#include <jarolift.h>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

Config config{};
int testSunEventMinutes = 0;
void jaroCmd(JaroCommand, uint16_t) {}
bool checkTimerTrigger(const s_cfg_timer &, uint8_t, uint8_t);

void timeValue(char (&buffer)[6], const char *value) {
  std::strncpy(buffer, value, sizeof(buffer));
  buffer[sizeof(buffer) - 1] = '\0';
}
s_cfg_timer sunTimer(uint8_t type, int offset, const char *minimum = nullptr,
                     const char *maximum = nullptr) {
  s_cfg_timer timer{};
  timer.type = type;
  timer.offset_value = offset;
  if (minimum) { timer.use_min_time = true; timeValue(timer.min_time_value, minimum); }
  if (maximum) { timer.use_max_time = true; timeValue(timer.max_time_value, maximum); }
  return timer;
}
void expect(s_cfg_timer timer, int event, const char *trigger, const char *oldTime = nullptr) {
  testSunEventMinutes = event;
  int hour = (std::atoi(trigger) / 100);
  int minute = std::atoi(trigger) % 100;
  assert(checkTimerTrigger(timer, hour, minute));
  if (oldTime) {
    hour = std::atoi(oldTime) / 100;
    minute = std::atoi(oldTime) % 100;
    assert(!checkTimerTrigger(timer, hour, minute));
  }
}
int main() {
  for (uint8_t type : {TYPE_SUNRISE, TYPE_SUNDOWN}) {
    // Both event types use complete minutes when the min clamp crosses an hour.
    expect(sunTimer(type, 30, "17:00", "21:30"), 15 * 60 + 56, "1700", "1726");
    expect(sunTimer(type, 30, nullptr, "21:30"), 15 * 60 + 56, "1626");
    expect(sunTimer(type, 30, nullptr, "21:30"), 21 * 60 + 40, "2130", "2110");

    // Min and max clamps within one hour, event inside the bounds, and exact edges.
    expect(sunTimer(type, 0, "10:40", "10:55"), 10 * 60 + 10, "1040", "1010");
    expect(sunTimer(type, 0, nullptr, "10:30"), 10 * 60 + 50, "1030", "1050");
    expect(sunTimer(type, 0, "10:20", "11:10"), 10 * 60 + 45, "1045");
    expect(sunTimer(type, 0, "10:20", "11:10"), 10 * 60 + 20, "1020");
    expect(sunTimer(type, 0, "10:20", "11:10"), 11 * 60 + 10, "1110");

    // Positive and negative offsets are applied before bounds are considered.
    expect(sunTimer(type, 15), 8 * 60 + 5, "0820");
    expect(sunTimer(type, -20), 8 * 60 + 5, "0745");
    expect(sunTimer(type, -20, "17:00"), 17 * 60 + 10, "1700", "1650");
  }

  // Fixed timers retain their exact HH:MM behavior and ignore sun settings.
  s_cfg_timer fixed{};
  fixed.type = TYPE_FIXED_TIME;
  timeValue(fixed.time_value, "17:00");
  fixed.use_min_time = fixed.use_max_time = true;
  timeValue(fixed.min_time_value, "18:00");
  timeValue(fixed.max_time_value, "16:00");
  assert(checkTimerTrigger(fixed, 17, 0));
  assert(!checkTimerTrigger(fixed, 17, 1));

  puts("PASS: sunrise/sunset offsets, complete-minute min/max clamps, exact bounds, old-time rejection, and fixed timers");
}
'''


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, default=ROOT / "src/timer.cpp",
                        help="timer.cpp source to compile (defaults to the repository source)")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="jarolift-timer-") as directory:
        temp = Path(directory)
        for name, content in HEADERS.items():
            (temp / name).write_text(content)
        (temp / "main.cpp").write_text(MAIN)
        binary = temp / "timer_limits"
        subprocess.run([
            "c++", "-std=c++17", "-I" + str(temp), "-I" + str(ROOT / "include"),
            str(args.source.resolve()), str(temp / "main.cpp"), "-o", str(binary),
        ], check=True)
        subprocess.run([str(binary)], check=True)


if __name__ == "__main__":
    main()
