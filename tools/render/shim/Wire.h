// Stub Wire for the native render env — see SPI.h. (Adafruit_GFX.h includes
// BusIO's I2C device header unconditionally; the paint code never uses it.)
#pragma once
#include "SPI.h"  // Supplies the GPIO/time stubs + TwoWire.
extern TwoWire Wire;
