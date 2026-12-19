// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <Arduino.h>
#include <helpers/NRF52Board.h>

// WisMesh TAP V1: RAK4631 (nRF52840) on a WisBlock base.
// Battery sense is A0 / Arduino pin 5, same divider family as stock RAK4631.
#ifndef PIN_VBAT_READ
  #define PIN_VBAT_READ 5
#endif
#ifndef ADC_MULTIPLIER
  #define ADC_MULTIPLIER (3 * 1.73 * 1.187 * 1000)
#endif

class RakTapV1Board : public NRF52BoardDCDC {
public:
  RakTapV1Board() : NRF52Board("RAK4631_OTA") {}

  void begin();

  uint16_t getBattMilliVolts() override {
    analogReadResolution(12);
    uint32_t raw = 0;
    for (int i = 0; i < 8; i++) raw += analogRead(PIN_VBAT_READ);
    raw /= 8;
    return (uint16_t)((ADC_MULTIPLIER * raw) / 4096);
  }

  const char* getManufacturerName() const override {
    return "RAK WisMesh Tap V1";
  }
};
