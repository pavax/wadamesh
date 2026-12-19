// SPDX-License-Identifier: GPL-3.0-or-later
#include <Arduino.h>
#include <Wire.h>
#include "RakTapV1Board.h"
#include <sys/time.h>

// Adafruit nRF52 newlib in this toolchain does not export the POSIX clock calls
// that ClockFloorRTC uses on ESP32. Keep a RAM timeval so set/get still work.
static struct timeval s_nrf_tv;

extern "C" int settimeofday(const struct timeval* tv, const struct timezone*) {
  if (!tv) return -1;
  s_nrf_tv = *tv;
  return 0;
}

extern "C" int gettimeofday(struct timeval* tv, void*) {
  if (!tv) return -1;
  *tv = s_nrf_tv;
  return 0;
}

void RakTapV1Board::begin() {
  NRF52BoardDCDC::begin();
  pinMode(PIN_VBAT_READ, INPUT);

#ifdef PIN_USER_BTN
  pinMode(PIN_USER_BTN, INPUT_PULLUP);
#endif

#if defined(PIN_BOARD_SDA) && defined(PIN_BOARD_SCL)
  Wire.setPins(PIN_BOARD_SDA, PIN_BOARD_SCL);
#endif
  Wire.begin();

  // 3V3_S (WB_IO2 / pin 34) powers the TFT, touch, and RAK12500.
  pinMode(PIN_3V3_EN, OUTPUT);
  digitalWrite(PIN_3V3_EN, HIGH);

  pinMode(SX126X_POWER_EN, OUTPUT);
  digitalWrite(SX126X_POWER_EN, HIGH);
  delay(10);
}
