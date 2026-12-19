// SPDX-License-Identifier: GPL-3.0-or-later
#include "RakTapV1Gps.h"
#include <Arduino.h>
#include <helpers/sensors/GpsGuard.h>

bool RakTapV1Gps::detect(uint32_t) {
  if (_detected) return true;
  // Shared 3V3_S rail (WB_IO2 / pin 34). Hold it high; do not power-cycle.
  pinMode(PIN_3V3_EN, OUTPUT);
  digitalWrite(PIN_3V3_EN, HIGH);
  delay(50);

  bool found = false;
  for (int attempt = 0; attempt < 3 && !found; attempt++) {
    if (attempt > 0) delay(100);
    found = _gnss.begin(Wire);
  }
  if (found) {
    // nRF52 is not ARDUINO_ARCH_ESP32, so the library defaults to repeated
    // starts. Those share Wire with the FT6336U and can stall both devices.
    _gnss.setI2cStopRestart(true);
    _gnss.setI2COutput(COM_TYPE_UBX);
    _gnss.enableGNSS(true, SFE_UBLOX_GNSS_ID_GPS);
    _gnss.enableGNSS(true, SFE_UBLOX_GNSS_ID_GALILEO);
    _gnss.enableGNSS(true, SFE_UBLOX_GNSS_ID_GLONASS);
    _gnss.enableGNSS(true, SFE_UBLOX_GNSS_ID_SBAS);
    _gnss.enableGNSS(true, SFE_UBLOX_GNSS_ID_BEIDOU);
    _gnss.enableGNSS(true, SFE_UBLOX_GNSS_ID_QZSS);
    _gnss.setMeasurementRate(1000);
    _gnss.setAutoPVT(true);
    _detected = true;
    Serial.println("[GPS] RAK12500 detected on I2C");
    return true;
  }
  Serial.println("[GPS] RAK12500 not found");
  return false;
}

void RakTapV1Gps::begin() {
  if (!_detected) detect(0);
  _gpsOn = _detected;
}

void RakTapV1Gps::stop() {
  _gpsOn = false;
  _fixOk = false;
}

void RakTapV1Gps::loop() {
  if (!_gpsOn || !_detected) return;
  const uint32_t now = millis();
  if ((int32_t)(now - _nextPollMs) < 0) return;
  _nextPollMs = now + 200;

  // AutoPVT makes getPVT non-blocking. A short wait is enough to drain I2C.
  // Do not poll from the UI: getGnssFixOk() defaults to a 1100 ms wait.
  if (!_gnss.getPVT(50)) return;
  _pvtSeen = true;

  // getGnssFixOk() can read an uncleared NAV-PVT record. A real fix needs a
  // 2D/3D solution, at least one satellite, and coordinates other than 0,0.
  // The status line used to print those zeros because isValid() went true
  // while the stored fix was still the zero default.
  const long lat = _gnss.getLatitude(0) / 10;
  const long lon = _gnss.getLongitude(0) / 10;
  const uint8_t fixType = _gnss.getFixType(0);
  const long sats = _gnss.getSIV(0);
  const bool realFix = _gnss.getGnssFixOk(0) && fixType >= 2 && sats > 0 &&
                       !(lat == 0 && lon == 0);
  _fixOk = realFix;
  if (realFix) {
    _lastFix.valid = true;
    _lastFix.latitude = lat;
    _lastFix.longitude = lon;
    _lastFix.altitude = _gnss.getAltitude(0);
    _lastFix.satellites = sats;
    _lastFix.timestamp = getTimestamp();
    _lastFix.acquiredAt = now;
  }
}

long RakTapV1Gps::getLatitude() { return _lastFix.valid ? _lastFix.latitude : 0; }
long RakTapV1Gps::getLongitude() { return _lastFix.valid ? _lastFix.longitude : 0; }
long RakTapV1Gps::getAltitude() { return _lastFix.valid ? _lastFix.altitude : 0; }
long RakTapV1Gps::satellitesCount() { return _detected ? _gnss.getSIV() : 0; }

bool RakTapV1Gps::isValid() {
  return _gpsOn && _detected && _fixOk;
}

long RakTapV1Gps::getTimestamp() {
  if (!_detected) return 0;
  return GpsGuard::epochFromFields(_gnss.getYear(), _gnss.getMonth(), _gnss.getDay(),
                                   _gnss.getHour(), _gnss.getMinute(), _gnss.getSecond());
}
