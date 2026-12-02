// Paint half of the UI: framebuffer drawing, shared by the device build and the
// native render harness (`pio run -e render`, see tools/render/pbm2png.py).
// Painters are pure: everything they render arrives via parameter or module
// getter; interaction state stays in ui.cpp. See docs/PLAN.md phase 0.
#pragma once

#include <Adafruit_GFX.h>
#include <stdint.h>

namespace ui_draw {

constexpr uint16_t kBlack = 0, kWhite = 1;

// Points the painters at a framebuffer: 1 bpp, 100 bytes/row, 800x480; bit 0 is
// black. Device: the papyrix display buffer (ui::begin); harness: its own.
void bindFrameBuffer(uint8_t* fb);
Adafruit_GFX& gfx();  // raw drawing (used by the screens that stay in ui.cpp)

// ---- shared geometry: painters here, tap handlers in ui.cpp ----
struct Btn {
  int16_t x, w;
};
constexpr int16_t kCellW = 400, kGridTop = 58, kGridCellH = 43, kGridH = 8 * kGridCellH;
constexpr int16_t kBarY = 404, kBtnY = 410, kBtnH = 52;
constexpr Btn kMinus5{8, 80}, kMinus1{96, 72}, kBpm{176, 152}, kPlus1{336, 72},
    kPlus5{416, 80}, kBeats{504, 100}, kStart{612, 120}, kBt{740, 52};
constexpr int16_t kNavBoxX = 652, kNavBoxY = 6, kNavBoxW = 144, kNavBoxH = 54;
constexpr int16_t kTileW = 124, kTileH = 128, kTileStep = 132, kTilesY = 70, kTilesX0 = 8;
constexpr int kPersonaCount = 6;

// text primitives (the screens that stay in ui.cpp draw with them too)
void drawText(int16_t x, int16_t y, uint8_t size, const char* text, uint16_t color = kBlack);
void drawBox(int16_t x, int16_t y, int16_t w, int16_t h, const char* label, bool filled,
             uint8_t size = 3);

// screen paints; persona/voice/notice arrive by parameter (interaction state,
// owned by ui.cpp), module state (ble/metronome/battery/practice) comes from
// the real modules on device and from src/render_stubs.cpp in the render env.
void drawVoice(int i, bool selected, int activeLayer);
void drawBar();                                     // metronome row + footer
void drawMain(int selectedVoice, int activeLayer);  // full settings screen
void drawHome(int persona, const char* notice, bool suppressBanner = false,
              bool playingNow = false);
void drawFooter(const char* notice = nullptr);

}  // namespace ui_draw
