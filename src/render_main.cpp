// Native render harness (pio run -e render): paints screens with the REAL
// drawing code — Adafruit_GFX, the classic glcdfont and our painters — onto a
// 1-bpp buffer, and writes PBM P4. tools/render/pbm2png.py converts to the
// committed docs/mockups PNGs; tools/render/fbdump2pbm.py converts device
// `dumpfb` captures to the same format so equivalence is a `cmp` away.
//
// Config: argv[1] output dir; then persona, voice, layer. Module values come
// from env overrides matching a device dumpfb capture (see src/render_stubs.cpp):
//   BPM BEATS RUNNING BLE_TEXT BAT_TEXT SESSION_MIN WEEK_MIN ALL_MIN
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "ui_draw.h"

static uint8_t fb[480 * 100];  // 100 bytes/row, 800x480, bit 0 = black

// Bus globals needed by the BusIO stubs (never used; see tools/render/shim/)
SPIClass SPI;
TwoWire Wire;
Stream Serial;

static void writePbm(const char* path) {
  FILE* f = fopen(path, "wb");
  if (!f) {
    fprintf(stderr, "cannot write %s\n", path);
    return;
  }
  fprintf(f, "P4\n800 480\n");
  for (int y = 0; y < 480; y++) {
    for (int b = 0; b < 100; b++)
      fputc(~fb[y * 100 + b], f);  // PBM: bit 1 = black; our fb: bit 0 = black
  }
  fclose(f);
  printf("wrote %s\n", path);
}

int main(int argc, char** argv) {
  const char* dir = argc > 1 ? argv[1] : ".";
  const int persona = argc > 2 ? atoi(argv[2]) : -1;
  const int voice = argc > 3 ? atoi(argv[3]) : 13;
  const int layer = argc > 4 ? atoi(argv[4]) : -1;
  char path[256];
  ui_draw::bindFrameBuffer(fb);

  if (persona >= 0) {  // armed home (PLAYING=1 turns the counting dot on)
    ui_draw::drawHome(persona, "", false, getenv("PLAYING") != nullptr);
    snprintf(path, sizeof(path), "%s/home_dragon.pbm", dir);
    writePbm(path);
  } else {  // nobody selected
    ui_draw::drawHome(-1, "");
    snprintf(path, sizeof(path), "%s/home_nobody.pbm", dir);
    writePbm(path);
  }

  // Settings screen
  ui_draw::drawMain(voice, layer);
  snprintf(path, sizeof(path), "%s/settings.pbm", dir);
  writePbm(path);

  return 0;
}
