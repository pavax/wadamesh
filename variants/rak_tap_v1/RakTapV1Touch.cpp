// SPDX-License-Identifier: GPL-3.0-or-later
#include "RakTapV1Touch.h"

#ifndef PIN_TOUCH_INT
  #define PIN_TOUCH_INT 10
#endif

static const uint8_t FT6336U_ADDR = 0x38;
static const uint8_t FT6336U_REG_TD_STATUS = 0x02;
static const uint8_t FT6336U_REG_G_MODE = 0xA4;
static const uint8_t FT6336U_REG_CTRL = 0x86;
static const uint8_t FT6336U_REG_CIPHER = 0xA0;

bool RakTapV1Touch::writeReg(uint8_t reg, uint8_t val) {
  if (!_wire) return false;
  _wire->beginTransmission(FT6336U_ADDR);
  _wire->write(reg);
  _wire->write(val);
  return _wire->endTransmission() == 0;
}

bool RakTapV1Touch::readRegs(uint8_t reg, uint8_t* buf, uint8_t len) {
  if (!_wire) return false;
  _wire->beginTransmission(FT6336U_ADDR);
  _wire->write(reg);
  // STOP, then read. A repeated start shares Wire with the RAK12500, and the
  // nRF52 TWIM path is unreliable if the GNSS poll leaves the bus suspended.
  if (_wire->endTransmission(true) != 0) return false;
  uint8_t got = _wire->requestFrom((int)FT6336U_ADDR, (int)len);
  if (got != len) return false;
  for (uint8_t i = 0; i < len; i++) buf[i] = _wire->read();
  return true;
}

bool RakTapV1Touch::probe(TwoWire& wire, const char* name) {
  wire.begin();
  wire.setClock(400000);
  delay(5);

  wire.beginTransmission(FT6336U_ADDR);
  if (wire.endTransmission() != 0) {
    Serial.printf("[TOUCH] no ACK at 0x%02X on %s\n", FT6336U_ADDR, name);
    return false;
  }

  _wire = &wire;
  uint8_t cipher = 0;
  if (!readRegs(FT6336U_REG_CIPHER, &cipher, 1)) {
    Serial.printf("[TOUCH] %s ACK but cipher read failed\n", name);
    _wire = nullptr;
    return false;
  }
  // RAK14014-FT6336U begin() accepts the chip when CIPHER_LOW is 0x02 (FT6336U).
  // Also accept a plain ACK if the ID byte is unread/zero, so a clone still works.
  if (cipher != 0x02 && cipher != 0x00 && cipher != 0x01 && cipher != 0x03) {
    Serial.printf("[TOUCH] %s unexpected cipher 0x%02X\n", name, cipher);
  }

  writeReg(FT6336U_REG_TD_STATUS, 0x01);
  writeReg(FT6336U_REG_G_MODE, 0x00);  // polling, not IRQ
  writeReg(FT6336U_REG_CTRL, 0x00);    // keep active
  _bus_name = name;
  _ok = true;
  Serial.printf("[TOUCH] FT6336U OK on %s cipher=0x%02X\n", name, cipher);
  return true;
}

bool RakTapV1Touch::begin() {
  pinMode(PIN_3V3_EN, OUTPUT);
  digitalWrite(PIN_3V3_EN, HIGH);
  delay(50);

  pinMode(PIN_TOUCH_INT, INPUT_PULLUP);

  // Working RAK/Meshtastic TAP V1 code uses default Wire (I2C1). Probe that first.
  if (probe(Wire, "I2C1")) return true;

  Wire1.setPins(PIN_WIRE1_SDA, PIN_WIRE1_SCL);
  if (probe(Wire1, "I2C2")) return true;

  _ok = false;
  _wire = nullptr;
  _bus_name = "none";
  Serial.println("[TOUCH] FT6336U not found on I2C1 or I2C2");
  return false;
}

int RakTapV1Touch::sample(uint16_t* x, uint16_t* y, uint16_t* raw_x_out, uint16_t* raw_y_out) {
  if (!_ok || !_wire) return -1;
  // The status UI restored 400 kHz on every read. GPS shares this bus.
  _wire->setClock(400000);
  uint8_t buf[5];
  if (!readRegs(FT6336U_REG_TD_STATUS, buf, 5)) return -1;
  if ((buf[0] & 0x0F) == 0) return 0;
  uint16_t raw_x = (uint16_t)(((buf[1] & 0x0F) << 8) | buf[2]);
  uint16_t raw_y = (uint16_t)(((buf[3] & 0x0F) << 8) | buf[4]);
  // Current map under test. The on-screen raw and mapped values show whether
  // this point lands on the button. Do not treat this map as confirmed.
  uint16_t sx = (raw_y < 320) ? raw_y : 319;
  uint16_t sy = (raw_x < 240) ? (uint16_t)(239 - raw_x) : 0;
  if (sx > 319) sx = 319;
  if (sy > 239) sy = 239;
  if (raw_x_out) *raw_x_out = raw_x;
  if (raw_y_out) *raw_y_out = raw_y;
  if (x) *x = sx;
  if (y) *y = sy;
  return 1;
}

bool RakTapV1Touch::read(uint16_t* x, uint16_t* y) {
  return sample(x, y) == 1;
}
