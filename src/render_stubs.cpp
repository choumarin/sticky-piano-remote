// Fake module state for the native render env (pio run -e render): ui_draw.cpp
// calls the real module headers; this file provides the data so the harness
// links without NimBLE, the fuel gauge or the practice backend. Values come
// from env overrides (matching a device `dumpfb` capture) with the documented
// mockup samples as defaults — that is what makes certifications a `cmp`.
// NOT compiled on device.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "battery.h"
#include "ble_midi.h"
#include "metronome.h"
#include "practice.h"

namespace {

const char* envStr(const char* key, const char* fallback) {
  const char* v = getenv(key);
  return v ? v : fallback;
}
long envNum(const char* key, long fallback) {
  const char* v = getenv(key);
  return v ? atol(v) : fallback;
}

}  // namespace

namespace ble {

State state() { return State::Connected; }
Cause cause() { return static_cast<Cause>(envNum("CAUSE", 5)); }
bool connected() { return cause() == Cause::Connected; }  // one source of truth
void statusText(char* buf, size_t n) {
  snprintf(buf, n, "%s", envStr("BLE_TEXT", "Connected: WIDI Master"));
}

}  // namespace ble

namespace battery {

void statusText(char* buf, size_t n) {
  snprintf(buf, n, "%s", envStr("BAT_TEXT", "Battery 66%  ~10h40"));
}

}  // namespace battery

namespace metronome {

int bpm() { return static_cast<int>(envNum("BPM", 80)); }
uint8_t beatsPerBar() { return static_cast<uint8_t>(envNum("BEATS", 4)); }
bool running() { return envNum("RUNNING", 0) != 0; }

}  // namespace metronome

namespace practice {

uint32_t sessionMinutes() { return static_cast<uint32_t>(envNum("SESSION_MIN", 4)); }
uint32_t week(int) { return static_cast<uint32_t>(envNum("WEEK_MIN", 0)); }
uint32_t allTime(int) { return static_cast<uint32_t>(envNum("ALL_MIN", 0)); }
bool inSession() { return envNum("SESSION_OPEN", 1) != 0; }
bool clockValid() { return envNum("CLOCK_VALID", 1) != 0; }

}  // namespace practice
