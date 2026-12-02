// Fake module state for the native render env (pio run -e render): ui_draw.cpp
// calls the real module headers; this file provides the data so the harness
// links without NimBLE, the fuel gauge or the practice backend. The injected
// values double as the documented mockup sample values. NOT compiled on device.
#include <stdio.h>

#include "battery.h"
#include "ble_midi.h"
#include "metronome.h"
#include "practice.h"

namespace ble {

State state() { return State::Connected; }
bool connected() { return true; }
void statusText(char* buf, size_t n) { snprintf(buf, n, "Connected: WIDI Master"); }

}  // namespace ble

namespace battery {

void statusText(char* buf, size_t n) { snprintf(buf, n, "Battery 66%%  ~10h40"); }

}  // namespace battery

namespace metronome {

int bpm() { return 80; }
uint8_t beatsPerBar() { return 4; }
bool running() { return false; }

}  // namespace metronome

namespace practice {

// Mockup sample values (2_home_dragon_midweek): session 4, no banked minutes yet.
uint32_t sessionMinutes() { return 4; }
uint32_t week(int) { return 0; }
uint32_t allTime(int) { return 0; }

}  // namespace practice
