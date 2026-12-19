// SPDX-License-Identifier: GPL-3.0-or-later
#include "RakTapV1Gps.h"
#include <Arduino.h>
#include <helpers/sensors/GpsGuard.h>

bool RakTapV1Gps::detect(uint32_t) {
  if (_detected) return true;
  pinMode(PIN_3V3_EN, OUTPUT);
  digitalWrite(PIN_3V3_EN, HIGH);
  delay(50);
  if (_gnss.begin(Wire)) {
    _gnss.setI2COutput(COM_TYPE_UBX);
    _gnss.setMeasurementRate(1000);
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
}

void RakTapV1Gps::loop() {
  if (!_gpsOn || !_detected) return;
  if (_gnss.getPVT(8)) {
    _pvtSeen = true;
    if (_gnss.getGnssFixOk()) {
      _lastFix.valid = true;
      _lastFix.latitude = _gnss.getLatitude() / 10;
      _lastFix.longitude = _gnss.getLongitude() / 10;
      _lastFix.altitude = _gnss.getAltitude();
      _lastFix.satellites = _gnss.getSIV();
      _lastFix.timestamp = getTimestamp();
      _lastFix.acquiredAt = millis();
    }
  }
}

long RakTapV1Gps::getLatitude() { return _lastFix.valid ? _lastFix.latitude : 0; }
long RakTapV1Gps::getLongitude() { return _lastFix.valid ? _lastFix.longitude : 0; }
long RakTapV1Gps::getAltitude() { return _lastFix.valid ? _lastFix.altitude : 0; }
long RakTapV1Gps::satellitesCount() { return _detected ? _gnss.getSIV() : 0; }

bool RakTapV1Gps::isValid() {
  if (!_gpsOn || !_detected) return false;
  if (!_pvtSeen) {
    if (!_gnss.getPVT(8)) return false;
    _pvtSeen = true;
  }
  return _gnss.getGnssFixOk();
}

long RakTapV1Gps::getTimestamp() {
  if (!_detected) return 0;
  return GpsGuard::epochFromFields(_gnss.getYear(), _gnss.getMonth(), _gnss.getDay(),
                                   _gnss.getHour(), _gnss.getMinute(), _gnss.getSecond());
}
