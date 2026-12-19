// SPDX-License-Identifier: GPL-3.0-or-later
#include "RakTapV1Gps.h"
#include <Arduino.h>
#include <helpers/sensors/GpsGuard.h>

bool RakTapV1Gps::detect(uint32_t) {
  if (_detected) return true;

  // Same shared-rail probe as meshcore-wismesh-tap RakI2cGpsDriver on TAP:
  // hold 3V3_S high, do not power-cycle, then run the same u-blox init.
  pinMode(PIN_3V3_EN, OUTPUT);
  digitalWrite(PIN_3V3_EN, HIGH);
  delay(50);

  if (!_gnss.begin(Wire)) {
    Serial.println("[GPS] RAK12500 not found");
    return false;
  }

  // Leave the SparkFun nRF52 default: repeated starts. Do not force STOP here.
  _gnss.setI2COutput(COM_TYPE_UBX);
  _gnss.enableGNSS(true, SFE_UBLOX_GNSS_ID_GPS);
  _gnss.enableGNSS(true, SFE_UBLOX_GNSS_ID_GALILEO);
  _gnss.enableGNSS(true, SFE_UBLOX_GNSS_ID_GLONASS);
  _gnss.enableGNSS(true, SFE_UBLOX_GNSS_ID_SBAS);
  _gnss.enableGNSS(true, SFE_UBLOX_GNSS_ID_BEIDOU);
  _gnss.enableGNSS(true, SFE_UBLOX_GNSS_ID_IMES);
  _gnss.enableGNSS(true, SFE_UBLOX_GNSS_ID_QZSS);
  _gnss.setMeasurementRate(1000);
  _gnss.saveConfigSelective(VAL_CFG_SUBSEC_IOPORT);

  _detected = true;
  _started = true;
  _pvtSeen = false;
  Serial.println("[GPS] RAK12500 detected on I2C");
  return true;
}

void RakTapV1Gps::begin() {
  if (!_detected) detect(0);
  if (!_detected) return;
  pinMode(PIN_3V3_EN, OUTPUT);
  digitalWrite(PIN_3V3_EN, HIGH);
  _started = true;
  _gpsOn = true;
  _pvtSeen = false;
}

void RakTapV1Gps::stop() {
  _started = false;
  _gpsOn = false;
  _fixOk = false;
}

bool RakTapV1Gps::hasFix() {
  if (!_started) return false;
  // Prior RakI2cGpsDriver: wait for one NAV-PVT, then accept gnssFixOK only.
  if (!_pvtSeen) {
    if (!_gnss.getPVT(8)) return false;
    _pvtSeen = true;
  }
  return _gnss.getGnssFixOk(8);
}

void RakTapV1Gps::loop() {
  if (!_gpsOn || !_detected) return;

  _fixOk = hasFix();
  if (_fixOk) {
    _lastFix.valid = true;
    _lastFix.latitude = _gnss.getLatitude(2) / 10;
    _lastFix.longitude = _gnss.getLongitude(2) / 10;
    _lastFix.altitude = _gnss.getAltitude(2);
    _lastFix.satellites = _gnss.getSIV(2);
    _lastFix.timestamp = getTimestamp();
    _lastFix.acquiredAt = millis();
  }
  if (_pvtSeen) {
    _sats = _gnss.getSIV(2);
    _fixType = _gnss.getFixType(2);
  }
}

long RakTapV1Gps::getLatitude() { return _fixOk ? _lastFix.latitude : 0; }
long RakTapV1Gps::getLongitude() { return _fixOk ? _lastFix.longitude : 0; }
long RakTapV1Gps::getAltitude() { return _fixOk ? _lastFix.altitude : 0; }
long RakTapV1Gps::satellitesCount() { return _sats; }

bool RakTapV1Gps::isValid() {
  return _gpsOn && _detected && _fixOk;
}

long RakTapV1Gps::getTimestamp() {
  if (!_detected) return 0;
  return GpsGuard::epochFromFields(_gnss.getYear(2), _gnss.getMonth(2), _gnss.getDay(2),
                                   _gnss.getHour(2), _gnss.getMinute(2), _gnss.getSecond(2));
}
