// Minimal Arduino shim for the native render env (pio run -e render): just
// enough of the Arduino core for Adafruit_GFX, Adafruit_GFX.cpp (which embeds
// glcdfont.c) and persona_art.h to compile and run on the host. NOT for
// device builds — the real Arduino core provides all of this there.
#pragma once

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#include "Print.h"  // Adafruit_GFX.h also includes it directly

#define PROGMEM
#define F(x) (x)
#define PSTR(x) (x)
#define pgm_read_byte(x) (*(const uint8_t*)(x))
#define pgm_read_word(x) (*(const uint16_t*)(x))
#define pgm_read_dword(x) (*(const uint32_t*)(x))
#ifndef min
#define min(a, b) (((a) < (b)) ? (a) : (b))
#endif
#ifndef max
#define max(a, b) (((a) > (b)) ? (a) : (b))
#endif
#define swap(a, b)     \
  {                    \
    typeof(a) t = (a); \
    (a) = (b);         \
    (b) = t;           \
  }
#define abs(x) ((x) > 0 ? (x) : -(x))
#define constrain(amt, low, high) \
  ((amt) < (low) ? (low) : ((amt) > (high) ? (high) : (amt)))

// BusIO stubs (SPI.h): no-op buses; the paint code never touches hardware.
#include "SPI.h"
