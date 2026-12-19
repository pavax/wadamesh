// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <Arduino.h>
#include <helpers/sensors/LocationProvider.h>
#include <SparkFun_u-blox_GNSS_Arduino_Library.h>
#include <Wire.h>

// RAK12500 (u-blox ZOE-M8Q) on the RAK4631 I2C bus. Probe only Wire;
// do not toggle WB_IO5 / pin 9 (housing power button).
class RakTapV1Gps : public LocationProvider {
  SFE_UBLOX_GNSS _gnss;
  bool _detected = false;
  bool _started = false;
  bool _pvtSeen = false;
  bool _fixOk = false;
  uint8_t _fixType = 0;
  long _sats = 0;
  bool hasFix();

public:
  bool detect(uint32_t timeout_ms) override;
  // autoDetect() stops the receiver unless the board asks to keep it.
  // TAP V1 has no GPS toggle on the status screen, and wadamesh never
  // reapplies gps_enabled after boot, so a successful detect must stay on.
  bool keepEnabledAfterDetection() const override { return true; }
  void begin() override;
  void sendSentence(const char* sentence) override { (void)sentence; }
  void reset() override {}
  void stop() override;
  void loop() override;
  bool isActive() override { return _started; }
  long getLatitude() override;
  long getLongitude() override;
  long getAltitude() override;
  long satellitesCount() override;
  bool isValid() override;
  long getTimestamp() override;
  bool pvtSeen() const { return _pvtSeen; }
  uint8_t fixType() const { return _fixType; }
  long sats() const { return _sats; }
};
