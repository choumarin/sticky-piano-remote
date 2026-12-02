// Paint half of the UI, extracted verbatim from ui.cpp (behaviour unchanged;
// see docs/PLAN.md phase 0). Everything here only writes the framebuffer.
#include "ui_draw.h"

#include <stdio.h>
#include <string.h>

#include "battery.h"
#include "ble_midi.h"
#include "config.h"
#include "metronome.h"
#include "persona_art.h"
#include "practice.h"

namespace ui_draw {

namespace {

uint8_t* fb = nullptr;

// 1 bpp framebuffer, 100 bytes per row, 800x480 landscape. Bit = 0 is black.
class FrameGfx : public Adafruit_GFX {
 public:
  FrameGfx() : Adafruit_GFX(800, 480) {}
  void drawPixel(int16_t x, int16_t y, uint16_t color) override {
    if (x < 0 || y < 0 || x >= 800 || y >= 480 || !fb) return;
    const uint8_t mask = 0x80 >> (x % 8);
    uint8_t& b = fb[y * 100 + x / 8];
    b = color ? (b | mask) : (b & ~mask);
  }
};

FrameGfx frameGfx;

const char* const kPersonaNames[kPersonaCount] = {"Prince", "Princess", "Dragon",
                                                  "Wizard", "Frog", "Robot"};
const uint8_t* const kPersonaBitmaps[kPersonaCount] = {
    persona_art::kPrince,   persona_art::kPrincess, persona_art::kDragon,
    persona_art::kWizard,   persona_art::kFrog,     persona_art::kRobot,
};

const char* layerName(int program) {
  switch (program) {
    case 48: case 49: return "Strings";
    case 88: case 89: return "Synth Pad";
    case 5: return "E.Piano 1";
    default: return "layer";
  }
}

// "Counting" cue (docs/PLAN.md §10): a large eighth note drawn immediately
// left of the big session number, at numeral height — the meter-running sign
// where the eyes already are. Eighth-note glyph, 9x14, scaled 5x on draw.
constexpr int16_t kNoteW = 9, kNoteH = 14;
constexpr uint8_t kNoteGlyph[kNoteH * 2] = {
    0x01, 0x00, 0x01, 0x80, 0x01, 0x80, 0x01, 0x00, 0x01, 0x00, 0x01, 0x80,
    0x01, 0x80, 0x01, 0x00, 0x01, 0x00, 0x3D, 0x00, 0x7E, 0x00, 0xFF, 0x00,
    0x7E, 0x00, 0x3C, 0x00,
};

void drawBitmapScaled(int16_t x, int16_t y, const uint8_t* bits, int16_t w, int16_t h,
                      int16_t scale) {
  for (int16_t yy = 0; yy < h; yy++)
    for (int16_t xx = 0; xx < w; xx++)
      if ((bits[yy * ((w + 7) / 8) + (xx >> 3)] >> (7 - (xx & 7))) & 1)
        gfx().fillRect(x + xx * scale, y + yy * scale, scale, scale, kBlack);
}

// Render '0' as the letter 'O': the classic font's zero has a center dot.
void zclean(char* s) {
  for (char* p = s; *p; p++)
    if (*p == '0') *p = 'O';
}

// Shared header chrome: title left, navigation box right (home + settings).
void drawHeader(const char* title, const char* nav) {
  gfx().fillRect(0, 0, 800, 58, kWhite);
  drawText(16, 18, 3, title);
  drawBox(kNavBoxX, 5, kNavBoxW, 46, nav, false);
}

}  // namespace

void bindFrameBuffer(uint8_t* buffer) { fb = buffer; }

Adafruit_GFX& gfx() { return frameGfx; }

void drawText(int16_t x, int16_t y, uint8_t size, const char* text, uint16_t color) {
  gfx().setTextColor(color);
  gfx().setTextSize(size);
  gfx().setCursor(x, y);
  gfx().print(text);
}

void drawBox(int16_t x, int16_t y, int16_t w, int16_t h, const char* label, bool filled,
             uint8_t size) {
  gfx().fillRoundRect(x, y, w, h, 8, filled ? kBlack : kWhite);
  gfx().drawRoundRect(x, y, w, h, 8, kBlack);
  gfx().drawRoundRect(x + 1, y + 1, w - 2, h - 2, 7, kBlack);
  while (size > 1 && (int16_t)strlen(label) * 6 * size > w - 10) size--;
  gfx().setTextColor(filled ? kWhite : kBlack);
  gfx().setTextSize(size);
  gfx().setCursor(x + (w - (int16_t)strlen(label) * 6 * size) / 2, y + (h - 7 * size) / 2);
  gfx().print(label);
}

// ---- Main screen: 2x8 voice grid + metronome bar ------------------------------

void drawVoice(int i, bool selected, int activeLayer) {
  const int16_t x = (i / 8) * kCellW, y = kGridTop + (i % 8) * kGridCellH;
  gfx().fillRect(x, y, kCellW, kGridCellH, selected ? kBlack : kWhite);
  if (!selected) gfx().drawFastHLine(x, y + kGridCellH - 1, kCellW, kBlack);
  if (i < 8) gfx().drawFastVLine(x + kCellW - 1, y, kGridCellH, kBlack);
  if (selected && activeLayer >= 0) {
    char buf[48];
    snprintf(buf, sizeof(buf), "%s + %s", cfg::kVoices[i].name, layerName(activeLayer));
    drawText(x + 16, y + 8, 3, buf, kWhite);
  } else {
    drawText(x + 16, y + 8, 3, cfg::kVoices[i].name, selected ? kWhite : kBlack);
  }
}

// Status line shared by all screens: BLE state / notice / battery.
void drawFooter(const char* notice) {
  char buf[64];
  ble::statusText(buf, sizeof(buf));
  drawText(8, 470, 1, buf);
  if (notice && notice[0]) drawText(300, 470, 1, notice);  // free middle of the status line
  battery::statusText(buf, sizeof(buf));
  drawText(560, 470, 1, buf);
}

void drawBar() {
  gfx().fillRect(0, kBarY - 4, 800, 480 - (kBarY - 4), kWhite);
  gfx().drawFastHLine(0, kBarY - 4, 800, kBlack);
  gfx().drawFastHLine(0, kBarY - 3, 800, kBlack);

  drawBox(kMinus5.x, kBtnY, kMinus5.w, kBtnH, "-5", false);
  drawBox(kMinus1.x, kBtnY, kMinus1.w, kBtnH, "-1", false);
  drawBox(kPlus1.x, kBtnY, kPlus1.w, kBtnH, "+1", false);
  drawBox(kPlus5.x, kBtnY, kPlus5.w, kBtnH, "+5", false);

  // bpm readout (tap → keypad), boxed so it reads as tappable
  char buf[48];
  gfx().drawRoundRect(kBpm.x, kBtnY, kBpm.w, kBtnH, 8, kBlack);
  snprintf(buf, sizeof(buf), "%d", metronome::bpm());
  drawText(kBpm.x + (kBpm.w - (int16_t)strlen(buf) * 24) / 2, kBtnY + 4, 4, buf);
  drawText(kBpm.x + (kBpm.w - 18) / 2, kBtnY + 42, 1, "bpm");

  const uint8_t beats = metronome::beatsPerBar();
  if (beats == 0) snprintf(buf, sizeof(buf), "click");
  else snprintf(buf, sizeof(buf), "%u/4", beats);
  drawBox(kBeats.x, kBtnY, kBeats.w, kBtnH, buf, false);
  drawBox(kStart.x, kBtnY, kStart.w, kBtnH, metronome::running() ? "STOP" : "START",
          metronome::running());
  drawBox(kBt.x, kBtnY, kBt.w, kBtnH, "BT", ble::connected());  // filled = connected

  drawFooter();
}

void drawMain(int selectedVoice, int activeLayer) {
  gfx().fillRect(0, 0, 800, 480, kWhite);
  drawHeader("Settings", "Practice");
  gfx().drawFastHLine(0, kGridTop, 800, kBlack);  // top of the voice grid
  for (int i = 0; i < cfg::kVoiceCount; i++) drawVoice(i, i == selectedVoice, activeLayer);
  drawBar();
}

// ---- Home screen: personas, session timer, week/all-time ----------------------

namespace {

// Banner copy (approved table, docs/PLAN.md phase 2): clock-invalid wins,
// an open session becomes "Session paused" with its held minutes, all other
// disconnections spell out their cause. No serial-command jargon on-screen.
void bannerCopy(char* headline, size_t hcap, char* sub1, size_t s1cap, char* sub2,
                size_t s2cap) {
  if (!practice::clockValid()) {
    snprintf(headline, hcap, "Clock not set");
    snprintf(sub1, s1cap, "Set the clock from a computer");
    sub2[0] = 0;
    return;
  }
  const ble::Cause cause = ble::cause();
  const char* causeSub =
      cause == ble::Cause::Off            ? "Turn Bluetooth on (BT button)"
      : cause == ble::Cause::Searching    ? "Looking for the piano..."
      : cause == ble::Cause::NotConnected ? "Tap BT to pick a device"
                                          : "Is the piano on?";  // Connecting/Retrying
  const bool held = practice::inSession() && practice::sessionMinutes() > 0;
  if (held) {
    char heldBuf[24];
    snprintf(heldBuf, sizeof(heldBuf), "Held at %lu minutes",
             (unsigned long)practice::sessionMinutes());
    zclean(heldBuf);
    snprintf(headline, hcap, "Session paused");
    snprintf(sub1, s1cap, "%s", heldBuf);
    snprintf(sub2, s2cap, "%s", causeSub);
  } else if (cause == ble::Cause::Off) {
    snprintf(headline, hcap, "Bluetooth off");
    snprintf(sub1, s1cap, "%s", causeSub);
    sub2[0] = 0;
  } else {
    snprintf(headline, hcap, "Not connected");
    snprintf(sub1, s1cap, "%s", causeSub);
    sub2[0] = 0;
  }
}

// Bordered box with an inverted title strip (plan §3 geometry: 200..600 x
// 220..352 — clears the tiles below y=198 and the stats row at y=376; white
// body, so FAST-refresh ghosting stays clean).
void drawBannerBox(const char* headline, const char* sub1, const char* sub2) {
  const int16_t X0 = 200, Y0 = 220, X1 = 600, Y1 = 352;
  gfx().fillRect(X0, Y0, X1 - X0, Y1 - Y0, kWhite);
  gfx().drawRoundRect(X0, Y0, X1 - X0, Y1 - Y0, 8, kBlack);
  gfx().drawRoundRect(X0 + 3, Y0 + 3, X1 - X0 - 6, Y1 - Y0 - 6, 6, kBlack);
  const int16_t tY0 = Y0 + 8, tH = 44;
  gfx().fillRect(X0 + 6, tY0, (X1 - X0) - 12, tH, kBlack);
  drawText((int16_t)(X0 + ((X1 - X0) - (int)strlen(headline) * 24) / 2), tY0 + 8, 4,
           headline, kWhite);
  int16_t y = tY0 + tH + 14;
  if (sub1[0]) {
    drawText((int16_t)(X0 + ((X1 - X0) - (int)strlen(sub1) * 12) / 2), y, 2, sub1);
    y += 22;
  }
  if (sub2[0])
    drawText((int16_t)(X0 + ((X1 - X0) - (int)strlen(sub2) * 12) / 2), y, 2, sub2);
}

}  // namespace

void drawHome(int persona, const char* notice, bool suppressBanner, bool playingNow) {
  gfx().fillRect(0, 0, 800, 480, kWhite);
  drawHeader("Practice", "Settings");

  for (int i = 0; i < kPersonaCount; i++) {
    const int16_t x = kTilesX0 + i * kTileStep;
    const bool sel = i == persona;
    if (sel) {
      // full-bleed band merges with the outer ring (mock-approved treatment)
      gfx().fillRoundRect(x - 2, kTilesY - 2, kTileW + 4, kTileH + 4, 10, kBlack);
      gfx().fillRoundRect(x + 1, kTilesY + 1, kTileW - 2, kTileH - 31, 7, kWhite);
      // the black band stays: bottom ~30 px, full width
    } else {
      gfx().drawRoundRect(x, kTilesY, kTileW, kTileH, 9, kBlack);
    }
    gfx().drawBitmap(x + (kTileW - 80) / 2, kTilesY + 8, kPersonaBitmaps[i], 80, 80, kBlack);
    drawText((int16_t)(x + (int16_t)(kTileW / 2 - strlen(kPersonaNames[i]) * 6)),
             (int16_t)(kTilesY + kTileH - 25), 2, kPersonaNames[i],
             sel ? kWhite : kBlack);
  }

  const bool armed = ble::cause() == ble::Cause::Connected && practice::clockValid();
  char h[24], s1[40], s2[40];
  if (!armed && !suppressBanner) {
    // unmissable: the counter zone spells out WHY nothing will be counted
    bannerCopy(h, sizeof(h), s1, sizeof(s1), s2, sizeof(s2));
    drawBannerBox(h, s1, s2);
  } else if (persona >= 0) {
    char buf[16];
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)practice::sessionMinutes());
    zclean(buf);
    drawText((int16_t)((800 - strlen(buf) * 60) / 2), 222, 10, buf);
    // a closed total must not masquerade as a live count (plan §5)
    const bool last = !practice::inSession() && practice::sessionMinutes() > 0;
    drawText((int16_t)((800 - (int)strlen(last ? "last session" : "session minutes") * 12) / 2),
             316, 2, last ? "last session" : "session minutes");
    // counting cue: big note glyph left of the number, at numeral height
    if (playingNow) {
      constexpr int16_t kScale = 5;  // 45x70 px, exactly the numeral height
      const size_t numW = strlen(buf) * 60;
      const int16_t numX = (800 - numW) / 2;
      drawBitmapScaled(numX - kNoteW * kScale - 16, 222, kNoteGlyph, kNoteW, kNoteH, kScale);
    }
  } else {
    const char* hint = "Tap yourself to start tracking";
    drawText((int16_t)((800 - strlen(hint) * 12) / 2), 250, 2, hint);
  }

  // Week / all time from the practice buckets. Minutes only — "1000 minutes"
  // reads better than hours (design rev 3), spelled out, label and value in
  // the same size. Session stays the dominant element. (Home notices, once
  // added, must not collide with these rows.)
  char b[24], a[24];
  snprintf(b, sizeof(b), "%lu minutes", (unsigned long)practice::week(persona));
  snprintf(a, sizeof(a), "%lu minutes", (unsigned long)practice::allTime(persona));
  zclean(b);
  zclean(a);
  drawText((int16_t)(210 - (int)strlen("this week") * 12), 376, 4, "this week");
  drawText((int16_t)(210 - (int)strlen(b) * 12), 410, 4, b);
  drawText((int16_t)(560 - (int)strlen("all time") * 12), 376, 4, "all time");
  drawText((int16_t)(560 - (int)strlen(a) * 12), 410, 4, a);

  drawFooter(notice);
}

}  // namespace ui_draw
