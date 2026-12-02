#include "ui.h"

#include <Arduino.h>
#include <Display.h>

#include "BoardSelector.h"
#include "HardwareIdentity.h"
#include "battery.h"
#include "ble_midi.h"
#include "config.h"
#include "metronome.h"
#include "practice.h"
#include "ui_draw.h"

// Driver tweak in lib/EInkDisplay (see docs/HARDWARE.md): keep the panel's
// drive voltages on between quick refreshes (695 -> ~515 ms per refresh).
namespace papyrix::hal {
extern uint8_t stickyFastTemp;
extern bool stickyKeepPowered;
}  // namespace papyrix::hal

namespace {

using ui_draw::kBlack;
using ui_draw::kWhite;
using ui_draw::kGridTop;   // tap geometry (paint lives in ui_draw.cpp)
using ui_draw::kGridCellH;
using ui_draw::kCellW;
using ui_draw::kGridH;
using ui_draw::kBarY;
using ui_draw::kNavBoxX;
using ui_draw::kNavBoxY;
using ui_draw::kNavBoxW;
using ui_draw::kNavBoxH;
using ui_draw::kTilesY;
using ui_draw::kTileW;
using ui_draw::kTileH;
using ui_draw::kTileStep;
using ui_draw::kTilesX0;
using ui_draw::kPersonaCount;

using ui_draw::drawBox;
using ui_draw::drawText;

// Handlers only change state and the framebuffer; tick() does one panel refresh
// for everything that happened meanwhile.
bool needRefresh = false;
bool needDeepRefresh = false;  // HALF_REFRESH: used when switching full screens
void requestRefresh(bool deep = false) {
  needRefresh = true;
  needDeepRefresh |= deep;
}

enum class Screen { Home, Main, Keypad, Bluetooth };
Screen screen = Screen::Home;

using Panel = papyrix::hal::Display;
Panel display;
uint8_t* fb = nullptr;

char notice[64] = "";
uint32_t noticeUntilMs = 0;

int selectedVoice = 0;
int activeLayer = -1;  // dual voice set on the piano: layer program on ch2 (-1 = none)

// ---- Main screen: 2x8 voice grid + metronome bar ------------------------------

struct Btn {
  int16_t x, w;
};
constexpr Btn kMinus5{8, 80}, kMinus1{96, 72}, kBpm{176, 152}, kPlus1{336, 72}, kPlus5{416, 80},
    kBeats{504, 100}, kStart{612, 120}, kBt{740, 52};
bool hit(const Btn& b, int16_t x) { return x >= b.x && x < b.x + b.w; }

void selectVoice(int v) {
  const int prev = selectedVoice;
  selectedVoice = v;
  if (screen != Screen::Main) return;
  ui_draw::drawVoice(prev, false, activeLayer);
  ui_draw::drawVoice(v, true, activeLayer);
  requestRefresh();
}

// ---- Tempo keypad ---------------------------------------------------------------

constexpr int16_t kKpTop = 100, kKpRowH = 92, kKpColW = 180, kKpLeft = 20;
constexpr int16_t kKpSideX = 580, kKpSideW = 200;
constexpr const char* kKpKeys[4][3] = {{"1", "2", "3"}, {"4", "5", "6"}, {"7", "8", "9"}, {"C", "0", "<"}};
char kpEntry[4] = "";

void drawKey(int16_t x, int16_t y, int16_t w, int16_t h, const char* label, bool filled) {
  drawBox(x + 4, y + 4, w - 8, h - 8, label, filled, 4);
}

void drawKeypadEntry() {
  ui_draw::gfx().fillRect(0, 0, 800, kKpTop, kWhite);
  char range[24];
  snprintf(range, sizeof(range), "Tempo (%d-%d):", cfg::kMinBpm, cfg::kMaxBpm);
  drawText(kKpLeft + 4, 34, 3, range);
  ui_draw::gfx().drawRoundRect(300, 14, 280, 72, 10, kBlack);
  ui_draw::gfx().drawRoundRect(301, 15, 278, 70, 9, kBlack);
  drawText(320, 26, 6, kpEntry[0] ? kpEntry : "_");
  drawText(600, 34, 3, "bpm");
}

void openKeypad() {
  screen = Screen::Keypad;
  kpEntry[0] = 0;
  ui_draw::gfx().fillRect(0, 0, 800, 480, kWhite);
  drawKeypadEntry();
  for (int r = 0; r < 4; r++)
    for (int c = 0; c < 3; c++)
      drawKey(kKpLeft + c * kKpColW, kKpTop + r * kKpRowH, kKpColW, kKpRowH, kKpKeys[r][c], false);
  drawKey(kKpSideX, kKpTop, kKpSideW, kKpRowH * 2, "CANCEL", false);
  drawKey(kKpSideX, kKpTop + kKpRowH * 2, kKpSideW, kKpRowH * 2, "OK", true);
  requestRefresh(true);
}

void backToMain() {
  screen = Screen::Main;
  ui_draw::drawMain(selectedVoice, activeLayer);
  requestRefresh(true);
}

void keypadTap(int16_t x, int16_t y) {
  if (y < kKpTop) return;
  const int r = (y - kKpTop) / kKpRowH;
  if (r > 3) return;
  if (x >= kKpSideX) {
    if (r >= 2) {  // OK
      const int v = atoi(kpEntry);
      if (v >= cfg::kMinBpm && v <= cfg::kMaxBpm) metronome::setBpm(v);
    }
    backToMain();  // OK (valid or not) and CANCEL
    return;
  }
  if (x < kKpLeft) return;
  const int c = (x - kKpLeft) / kKpColW;
  if (c > 2) return;
  const char k = kKpKeys[r][c][0];
  const size_t len = strlen(kpEntry);
  if (k == 'C') kpEntry[0] = 0;
  else if (k == '<') { if (len) kpEntry[len - 1] = 0; }
  else if (len < 3 && !(len == 0 && k == '0')) { kpEntry[len] = k; kpEntry[len + 1] = 0; }
  drawKeypadEntry();
  requestRefresh();
}

// ---- Bluetooth screen --------------------------------------------------------------

constexpr int16_t kBtListY = 204, kBtRowH = 54;

void drawBluetooth() {
  ui_draw::gfx().fillRect(0, 0, 800, 480, kWhite);
  drawText(16, 20, 4, "Bluetooth");
  drawBox(632, 8, 160, 56, "BACK", false);

  char buf[64];
  ble::statusText(buf, sizeof(buf));
  drawText(16, 80, 2, buf);

  const bool on = ble::enabled();
  drawBox(16, 110, 240, 56, on ? "BT: ON" : "BT: OFF", on);
  drawBox(272, 110, 180, 56, ble::state() == ble::State::Scanning ? "..." : "SCAN", false);
  drawBox(468, 110, 260, 56, "DISCONNECT", false);

  const char* hint = !on ? "Turn Bluetooth on to connect."
                     : ble::state() == ble::State::Scanning ? "Scanning for devices (4 s)..."
                     : !ble::scanDone()                     ? "Tap SCAN to find devices."
                     : ble::deviceCount() == 0              ? "No devices found. Tap SCAN to retry."
                                                            : "Tap a device to connect:";
  drawText(16, 180, 2, hint);
  if (!on) return;

  for (int i = 0; i < ble::deviceCount(); i++) {
    const ble::Device& d = ble::device(i);
    const int16_t y = kBtListY + i * kBtRowH;
    const bool target = ble::isTarget(d);
    ui_draw::gfx().fillRoundRect(16, y, 768, kBtRowH - 4, 8, target ? kBlack : kWhite);
    ui_draw::gfx().drawRoundRect(16, y, 768, kBtRowH - 4, 8, kBlack);
    ui_draw::gfx().setTextColor(target ? kWhite : kBlack);
    ui_draw::gfx().setTextSize(3);
    ui_draw::gfx().setCursor(30, y + 6);
    ui_draw::gfx().print(d.name);
    ui_draw::gfx().setTextSize(1);
    ui_draw::gfx().setCursor(30, y + 36);
    ui_draw::gfx().printf("%s   %d dBm%s%s", d.addr, d.rssi, d.midi ? "   MIDI" : "",
                          target ? (ble::connected() ? "   connected" : "   selected") : "");
  }
}

void openBluetooth() {
  screen = Screen::Bluetooth;
  if (ble::enabled() && !ble::scanDone()) ble::requestScan();  // first visit: scan right away
  drawBluetooth();
  requestRefresh(true);
}

void bluetoothTap(int16_t x, int16_t y) {
  if (y < 72) {
    if (x >= 632) backToMain();
    return;
  }
  if (y >= 110 && y < 166) {
    if (x >= 16 && x < 256) ble::setEnabled(!ble::enabled());
    else if (x >= 272 && x < 452) ble::requestScan();
    else if (x >= 468 && x < 728) ble::requestDisconnect();
    drawBluetooth();
    requestRefresh();
    return;
  }
  if (y >= kBtListY && ble::enabled()) {
    const int i = (y - kBtListY) / kBtRowH;
    if (i < ble::deviceCount()) ble::requestConnect(i);
  }
}

// ---- Home screen: personas, session timer, week/all-time ----------------------

int persona = -1;  // -1 = nobody selected: not recording

// Persona + session + bucket state lives in src/practice.cpp (main loop owns
// it). The UI reads display values and forwards persona taps.
static bool personaSynced = false;  // pick up the persisted selection once

int currentPersona() {  // same lazy pick-up drawHome() used to do (phase 0 hoist)
  if (!personaSynced) {
    persona = practice::selectedPersona();  // persisted selection
    personaSynced = true;
  }
  return persona;
}

// Rendered-state key (phase 1 of docs/PLAN.md): the Home screen repaints only
// when something VISIBLE changes — persona, displayed minutes, the footer
// strings or a notice — never on raw BLE flag churn (that was a full-panel
// refresh every ~3 s while the WIDI retry loop ran, i.e. whenever the piano
// was off). ble::statusText is retry-stable by design; battery::statusText
// changes at most per gauge poll. All Home repaints funnel through paintHome()
// so the key always describes what is on the panel.
char homeKey[256] = "";  // worst case ~180 chars (long notices); never truncate

uint32_t bootMs = 0;  // boot grace: banner suppressed for the first seconds (plan D2)
bool bannerSuppressed() { return millis() - bootMs < 10000; }

// The counting-dot state (docs/PLAN.md §10): a "piano heard recently" cue on
// its own 45 s hold — longer than the 15 s counting window, so mid-session
// pauses don't flicker it, and never a claim about what has been banked.
bool playingNow() {
  const uint32_t last = ble::lastPlayTick();
  return last && millis() - last < cfg::kCountingHoldMs;
}

// One evaluation per pass: banner suppression and the counting dot arrive as
// parameters everywhere (key + paint must agree; re-deriving between them
// would straddle a window and drift the key from the panel — phase-1 rule).
void updateHomeKey(char* key, size_t n, bool suppress, bool playing) {
  char bleBuf[64], batBuf[64];
  ble::statusText(bleBuf, sizeof(bleBuf));
  battery::statusText(batBuf, sizeof(batBuf));
  snprintf(key, n, "p%d s%lu w%lu a%lu|c%d so%d g%d n%d|%s|%s|%s", currentPersona(),
           (unsigned long)practice::sessionMinutes(),
           (unsigned long)practice::week(currentPersona()),
           (unsigned long)practice::allTime(currentPersona()),
           (int)practice::clockValid(), (int)practice::inSession(),
           (int)suppress, (int)playing, bleBuf, batBuf, notice);
}

void paintHome() {
  const bool suppress = bannerSuppressed(), playing = playingNow();
  ui_draw::drawHome(currentPersona(), notice, suppress, playing);
  updateHomeKey(homeKey, sizeof(homeKey), suppress, playing);
}

void homeTap(int16_t x, int16_t y) {
  if (x >= kNavBoxX && x < kNavBoxX + kNavBoxW && y < kNavBoxY + kNavBoxH) {
    screen = Screen::Main;
    ui_draw::drawMain(selectedVoice, activeLayer);
    requestRefresh(true);
    return;
  }
  if (y >= kTilesY && y < kTilesY + kTileH) {
    for (int i = 0; i < kPersonaCount; i++) {
      const int16_t x0 = kTilesX0 + i * kTileStep;
      if (x >= x0 && x < x0 + kTileW) {
        if (persona != i) {
          persona = i;
          practice::setPersona(i);  // credits the old session, starts fresh
          paintHome();
          requestRefresh(true);
        }
        return;
      }
    }
  }
}

// ---- Main-screen taps -------------------------------------------------------------

void barTap(int16_t x) {
  if (hit(kBpm, x)) return openKeypad();
  if (hit(kBt, x)) return openBluetooth();
  if (hit(kMinus5, x)) metronome::setBpm(metronome::bpm() - 5);
  else if (hit(kMinus1, x)) metronome::setBpm(metronome::bpm() - 1);
  else if (hit(kPlus1, x)) metronome::setBpm(metronome::bpm() + 1);
  else if (hit(kPlus5, x)) metronome::setBpm(metronome::bpm() + 5);
  else if (hit(kBeats, x)) metronome::cycleBeatsPerBar();
  else if (hit(kStart, x)) metronome::setRunning(!metronome::running());
  else return;
  ui_draw::drawBar();
  requestRefresh();
}

void mainTap(int16_t x, int16_t y) {
  if (x >= kNavBoxX && x < kNavBoxX + kNavBoxW && y < kNavBoxH) {  // home
    screen = Screen::Home;
    paintHome();
    requestRefresh(true);
    return;
  }
  if (y >= kBarY) return barTap(x);
  if (y < kGridTop || y >= kGridTop + kGridH) return;
  const int col = x / kCellW;
  if (col < 0 || col > 1) return;
  const int v = col * 8 + (y - kGridTop) / kGridCellH;
  if (v < 0 || v >= cfg::kVoiceCount || v == selectedVoice) return;
  const cfg::Voice& voice = cfg::kVoices[v];
  Serial.printf("select '%s'\n", voice.name);
  // Send first so the piano switches immediately; the e-ink refresh follows.
  midi::sendBankProgram(cfg::kVoiceChannel, cfg::kBankMsb, voice.bankLsb, voice.program);
  activeLayer = -1;
  selectVoice(v);
}

}  // namespace

namespace ui {

bool begin(bool baseline) {
  bootMs = millis();
  papyrix::board::selectPanel(papyrix::board::HardwareIdentity::instance());
  const auto init = display.begin();
  if (init != Panel::InitResult::Ok) {
    Serial.printf("display init failed (%u)\n", (unsigned)init);
    return false;
  }
  fb = display.getFrameBuffer();  // only valid after begin()
  ui_draw::bindFrameBuffer(fb);
  if (baseline) {
    paintHome();                                 // seeds the rendered-state key
    display.displayBuffer(Panel::FULL_REFRESH);  // clean baseline
  }
  papyrix::hal::stickyFastTemp = 0x19;          // fixed 25 C enables the keep-powered path
  papyrix::hal::stickyKeepPowered = true;
  return true;
}

void handleTap(int16_t x, int16_t y) {
  switch (screen) {
    case Screen::Home: homeTap(x, y); break;
    case Screen::Main: mainTap(x, y); break;
    case Screen::Keypad: keypadTap(x, y); break;
    case Screen::Bluetooth: bluetoothTap(x, y); break;
  }
}

void tick() {
  // Voice picked on the piano's own panel (grid lives on the settings screen).
  const int v = midi::takeSyncedVoice();
  if (v >= 0 && v != selectedVoice) selectVoice(v);

  int layer;
  if (midi::takeLayerUpdate(layer) && layer != activeLayer) {
    activeLayer = layer;
    if (screen == Screen::Main) {
      ui_draw::drawVoice(selectedVoice, true, activeLayer);
      requestRefresh();
    }
  }

  if (screen == Screen::Home) {
    // Session timer + persona tiles (state lives in practice.cpp). Redraws are
    // key-driven: only visible changes repaint (phase 1, docs/PLAN.md).
    static uint32_t lastBatteryMs = 0;
    if (millis() - lastBatteryMs > 60000) {  // keep the gauge data fresh
      lastBatteryMs = millis();
      battery::update();
    }
    if (notice[0] && (int32_t)(millis() - noticeUntilMs) > 0) notice[0] = 0;

    // single evaluation per pass — see updateHomeKey comment above
    const bool suppress = bannerSuppressed();
    const bool playing = playingNow();
    char key[256];
    updateHomeKey(key, sizeof(key), suppress, playing);
    if (strcmp(key, homeKey) != 0) {
      strlcpy(homeKey, key, sizeof(homeKey));
      ui_draw::drawHome(currentPersona(), notice, suppress, playing);
      Serial.println("home repaint (state changed)");
      requestRefresh();
    }
  }

  // Bluetooth state and battery line (settings/bluetooth screens).
  if (ble::takeChanged()) {
    if (screen == Screen::Bluetooth) drawBluetooth(), requestRefresh();
    else if (screen == Screen::Main) ui_draw::drawBar(), requestRefresh();
  }
  static uint32_t lastBatteryMs = 0;
  if (screen != Screen::Home && millis() - lastBatteryMs > 60000) {
    lastBatteryMs = millis();
    if (battery::update() && screen == Screen::Main) ui_draw::drawBar(), requestRefresh();
  }

  if (notice[0] && (int32_t)(millis() - noticeUntilMs) > 0) {
    notice[0] = 0;
    if (screen == Screen::Main) ui_draw::drawBar(), requestRefresh();
  }

  if (needRefresh) {
    const bool deep = needDeepRefresh;
    needRefresh = needDeepRefresh = false;
    display.displayBuffer(deep ? Panel::HALF_REFRESH : Panel::FAST_REFRESH);
    return;  // straight back to the loop: taps made during the refresh are queued
  }
  delay(5);
}

void showNotice(const char* text, uint32_t forMs) {
  strlcpy(notice, text, sizeof(notice));
  noticeUntilMs = millis() + forMs;
  if (screen == Screen::Main) ui_draw::drawBar(), requestRefresh();
}

// Ground truth for the render harness: paints are only "device-faithful" if
// this framebuffer matches the harness output byte for byte (docs/PLAN.md
// phase 0). Prints the current paint inputs first so the harness stubs can be
// configured to the same state, then the raw 48000-byte buffer as hex (no
// echo on the command; single line for easy capture).
void dumpFb() {
  char buf[64];
  ble::statusText(buf, sizeof(buf));
  Serial.printf("fbenv persona=%d voice=%d layer=%d notice=%d bpm=%d beats=%u running=%d "
                "session=%lu week=%lu all=%lu cv=%d so=%d ble='%s'\n",
                currentPersona(), selectedVoice, activeLayer, (int)(notice[0] != 0),
                metronome::bpm(), metronome::beatsPerBar(), (int)metronome::running(),
                (unsigned long)practice::sessionMinutes(),
                (unsigned long)practice::week(currentPersona()),
                (unsigned long)practice::allTime(currentPersona()),
                (int)practice::clockValid(), (int)practice::inSession(), buf);
  battery::statusText(buf, sizeof(buf));
  Serial.printf("fbbat '%s'\n", buf);
  if (!fb) {
    Serial.println("fbhex  (no framebuffer)");
    return;
  }
  Serial.print("fbhex ");
  static char hex[257];
  for (int i = 0; i < 100 * 480; i += 128) {  // chunked writes keep the UART happy
    for (int j = 0; j < 128 && i + j < 100 * 480; j++)
      snprintf(hex + j * 2, 3, "%02x", fb[i + j]);
    Serial.print(hex);
  }
  Serial.println();
}

// Serial-driven repaint, equivalent to a tap for the render certification
// (the agent can capture dumps but cannot touch the panel). Also handy to
// redraw after live state changes during diagnostics.
void paintDebug(const char* what) {
  if (strcmp(what, "main") == 0) {
    screen = Screen::Main;
    ui_draw::drawMain(selectedVoice, activeLayer);
  } else if (strcmp(what, "home") == 0) {
    screen = Screen::Home;
    paintHome();
  } else if (strcmp(what, "noone") == 0) {
    screen = Screen::Home;
    persona = -1;
    personaSynced = true;  // keep the debug override; a later paint re-syncs
    paintHome();
  } else {
    int i = -1;
    if (sscanf(what, "persona %d", &i) == 1 && i >= 0 && i < kPersonaCount) {
      persona = i;
      practice::setPersona(i);  // same path as a tile tap (credits old session)
      screen = Screen::Home;
      paintHome();
    } else {
      Serial.println("paint: home | noone | main | persona <0-5>");
      return;
    }
  }
  requestRefresh(false);
}

void showOffScreen(bool idle, int percent) {
  auto& gfx = ui_draw::gfx();
  gfx.fillRect(0, 0, 800, 480, kWhite);
  drawText((800 - 3 * 36) / 2, 170, 6, "Off");
  const char* hint = "Press the power button to turn on";
  drawText((800 - (int16_t)strlen(hint) * 12) / 2, 260, 2, hint);
  if (idle) {
    const char* why = "(turned off after 10 minutes without use)";
    drawText((800 - (int16_t)strlen(why) * 12) / 2, 300, 2, why);
  }
  if (percent >= 0) {
    constexpr int16_t kW = 320, kH = 28;
    const int16_t x = (800 - kW) / 2, y = idle ? 344 : 324;
    gfx.drawRoundRect(x, y, kW, kH, 8, kBlack);
    gfx.drawRoundRect(x + 1, y + 1, kW - 2, kH - 2, 7, kBlack);
    gfx.fillRect(x + 5, y + 5, (kW - 10) * percent / 100, kH - 10, kBlack);
    char label[24];
    snprintf(label, sizeof(label), "Battery %d%%", percent);
    drawText((800 - (int16_t)strlen(label) * 12) / 2, y + kH + 14, 2, label);
  }
  display.displayBuffer(Panel::FULL_REFRESH, true);
  display.deepSleep();
}

}  // namespace ui
