// Stub SPI/Wire/GPIO for the native render env. The paint code never touches
// a bus; these exist only so Adafruit_GFX's unconditional BusIO includes (and
// BusIO's .cpp files) compile on the host. Everything is a no-op.
#pragma once

#include <stdint.h>

#define LOW 0
#define HIGH 1
#define INPUT 0
#define OUTPUT 1
#define LSBFIRST 0
#define MSBFIRST 1
// BusIO picks these up through platform typedefs; keep them int so Adafruit
// constructors taking (…, int dataOrder, int mode, SPIClass*) bind on the host.
typedef int BitOrder;
#define SPI_LSBFIRST LSBFIRST
#define SPI_MSBFIRST MSBFIRST
#define SPI_MODE0 0
#define SPI_MODE1 1
#define SPI_MODE2 2
#define SPI_MODE3 3
// Arduino "F()" helper type (only referenced in signatures we never call)
class __FlashStringHelper;
inline float radians(float deg) { return deg * 0.017453292519943295f; }

inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
inline int digitalRead(int) { return HIGH; }
inline void delay(unsigned long) {}
inline void delayMicroseconds(unsigned int) {}
inline unsigned long millis() { static unsigned long t; return t += 5; }
inline unsigned long micros() { static unsigned long t; return t += 1000; }
inline void yield() {}

class SPISettings {
 public:
  SPISettings() {}
  SPISettings(uint32_t, uint8_t, uint8_t) {}
};

class SPIClass {
 public:
  void begin() {}
  void end() {}
  void beginTransaction(SPISettings) {}
  void endTransaction() {}
  void setBitOrder(uint8_t) {}
  void setDataMode(uint8_t) {}
  void setClockDivider(uint8_t) {}
  uint8_t transfer(uint8_t x) { return x; }
  void transfer(void* buf, size_t len) { (void)buf; (void)len; }
  void transferBytes(const uint8_t* tx, uint8_t* rx, size_t len) {
    (void)tx; (void)rx; (void)len;
  }
};
extern SPIClass SPI;

class TwoWire {
 public:
  void begin() {}
  void end() {}
  void setClock(uint32_t) {}
  void beginTransmission(uint8_t) {}
  uint8_t endTransmission(bool = true) { return 0; }
  uint8_t requestFrom(uint8_t, uint8_t) { return 0; }
  uint8_t requestFrom(uint8_t, uint8_t, uint8_t) { return 0; }
  size_t write(uint8_t) { return 1; }
  size_t write(const uint8_t*, size_t n) { return n; }
  int available() { return 0; }
  int read() { return -1; }
};
extern TwoWire Wire;
