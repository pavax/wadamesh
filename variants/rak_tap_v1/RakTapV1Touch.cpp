// SPDX-License-Identifier: GPL-3.0-or-later
#include "RakTapV1Touch.h"
#include <Wire.h>

#ifndef PIN_TOUCH_SDA
  #define PIN_TOUCH_SDA 24
#endif
#ifndef PIN_TOUCH_SCL
  #define PIN_TOUCH_SCL 25
#endif
#ifndef PIN_TOUCH_INT
  #define PIN_TOUCH_INT 10
#endif

static const uint8_t FT6336U_ADDR = 0x38;
// Wire1 is the WisBlock I2C2 bus on RAK4631 (SDA=24, SCL=25).

bool RakTapV1Touch::writeReg(uint8_t reg, uint8_t val) {
  Wire1.beginTransmission(FT6336U_ADDR);
  Wire1.write(reg);
  Wire1.write(val);
  return Wire1.endTransmission() == 0;
}

bool RakTapV1Touch::readRegs(uint8_t reg, uint8_t* buf, uint8_t len) {
  Wire1.beginTransmission(FT6336U_ADDR);
  Wire1.write(reg);
  if (Wire1.endTransmission(false) != 0) return false;
  uint8_t got = Wire1.requestFrom((int)FT6336U_ADDR, (int)len);
  if (got != len) return false;
  for (uint8_t i = 0; i < len; i++) buf[i] = Wire1.read();
  return true;
}

bool RakTapV1Touch::begin() {
  pinMode(PIN_3V3_EN, OUTPUT);
  digitalWrite(PIN_3V3_EN, HIGH);
  pinMode(PIN_TOUCH_INT, INPUT_PULLUP);

  Wire1.begin();
  Wire1.setClock(400000);
  delay(10);

  Wire1.beginTransmission(FT6336U_ADDR);
  if (Wire1.endTransmission() != 0) {
    Serial.println("[TOUCH] FT6336U not found on I2C2");
    _ok = false;
    return false;
  }
  writeReg(0x00, 0x00);
  _ok = true;
  Serial.println("[TOUCH] FT6336U OK");
  return true;
}

bool RakTapV1Touch::read(uint16_t* x, uint16_t* y) {
  if (!_ok) return false;
  uint8_t buf[5];
  if (!readRegs(0x02, buf, 5)) return false;
  if ((buf[0] & 0x0F) == 0) return false;
  uint16_t rx = (uint16_t)(((buf[1] & 0x0F) << 8) | buf[2]);
  uint16_t ry = (uint16_t)(((buf[3] & 0x0F) << 8) | buf[4]);
  // Landscape 320x240: swap the native portrait report.
  uint16_t sx = ry;
  uint16_t sy = (rx < 240) ? (uint16_t)(239 - rx) : 0;
  if (sx > 319) sx = 319;
  if (sy > 239) sy = 239;
  if (x) *x = sx;
  if (y) *y = sy;
  return true;
}
