// Minimal Print base for the native render shim (included by Arduino.h AND
// directly by Adafruit_GFX.h — hence its own guard/file).
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

class Print {
 public:
  virtual size_t write(uint8_t) = 0;
  virtual size_t write(const uint8_t* buf, size_t n) {
    for (size_t i = 0; i < n; i++) write(buf[i]);
    return n;
  }
  size_t print(const char* s) { return write((const uint8_t*)s, strlen(s)); }
  size_t print(char c) { return write((uint8_t)c); }
  size_t println() { return print("\r\n"); }
  size_t println(const char* s) { return print(s) + println(); }
};

// Referenced in Adafruit_GFX print() overloads; never used by the paint code.
class String {
 public:
  String(const char* = "") {}
  unsigned int length() const { return 0; }
  const char* c_str() const { return ""; }
};

// Stream: BusIO's BusIO_Register pretty-printer (print/println defaults to
// &Serial). Never invoked by the paint code; exists to link.
#define HEX 16
#define DEC 10
class Stream : public Print {
 public:
  size_t write(uint8_t) override { return 1; }
  void print(unsigned long, int = DEC) {}
  void print(uint32_t v, int = DEC) { (void)v; }
  void print(int, int = DEC) {}
  void print(const char* s) { Print::print(s); }
  void println() {}
  void println(const char* s) { Print::println(s); }
};
extern Stream Serial;
