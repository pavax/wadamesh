// SPDX-License-Identifier: GPL-3.0-or-later
#include <Arduino.h>
#include <SPI.h>
#include <helpers/ArduinoHelpers.h>
#include "target.h"
#include "RakTapV1Gps.h"
#include <helpers/ui/MomentaryButton.h>

RakTapV1Board board;

// RAK4631 Arduino SPI is the WisBlock IO bus (TFT). LoRa is on the module SPI.
static SPIClass loraSPI(NRF_SPIM3, P_LORA_MISO, P_LORA_SCLK, P_LORA_MOSI);
RADIO_CLASS radio = new Module(P_LORA_NSS, P_LORA_DIO_1, P_LORA_RESET, P_LORA_BUSY, loraSPI);
WRAPPER_CLASS radio_driver(radio, board);

VolatileRTCClock fallback_clock;
ClockFloorRTC rtc_clock(fallback_clock);

#if ENV_INCLUDE_GPS
  RakTapV1Gps gps;
  EnvironmentSensorManager sensors(gps);
#else
  EnvironmentSensorManager sensors;
#endif

#ifdef DISPLAY_CLASS
  DISPLAY_CLASS display;
  MomentaryButton user_btn(PIN_USER_BTN, 1000, true, true);
#endif

bool radio_init() {
  rtc_clock.begin(Wire);
  loraSPI.begin();
  return radio.std_init(&loraSPI);
}

mesh::LocalIdentity radio_new_identity() {
  RadioNoiseListener rng(radio);
  return mesh::LocalIdentity(&rng);
}
