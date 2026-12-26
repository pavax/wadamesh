// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <Arduino.h>
#include <Wire.h>

// FT6336U on WisMesh TAP V1 / RAK14014.
// RAK14014 exposes SDA_R28 on WisBlock I2C1 (Wire, 13/14) and SDA_R26 on I2C2
// (Wire1, 24/25). Probe both. INT is WB_IO6 (GPIO 10). No dedicated touch reset.
class RakTapV1Touch {
public:
  bool begin();
  bool read(uint16_t* x, uint16_t* y);
  // 1 = finger down, 0 = released, -1 = I2C read failed.
  // raw_x/raw_y are the controller coordinates before the landscape map.
  int sample(uint16_t* x, uint16_t* y, uint16_t* raw_x = nullptr, uint16_t* raw_y = nullptr);
  bool ready() const { return _ok; }
  const char* busName() const { return _bus_name; }

private:
  bool _ok = false;
  TwoWire* _wire = nullptr;
  const char* _bus_name = "none";
  bool probe(TwoWire& wire, const char* name);
  bool writeReg(uint8_t reg, uint8_t val);
  bool readRegs(uint8_t reg, uint8_t* buf, uint8_t len);
};
