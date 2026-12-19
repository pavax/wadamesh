// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <Arduino.h>

// FT6336U on WisBlock I2C2 (SDA=24, SCL=25, INT=10). Not the TAP V2 FT5x06 pins.
class RakTapV1Touch {
public:
  bool begin();
  bool read(uint16_t* x, uint16_t* y);
  bool ready() const { return _ok; }

private:
  bool _ok = false;
  bool writeReg(uint8_t reg, uint8_t val);
  bool readRegs(uint8_t reg, uint8_t* buf, uint8_t len);
};
