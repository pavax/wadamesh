// SPDX-License-Identifier: GPL-3.0-or-later
#include "RakTapV1UITask.h"
#include "RakTapV1Gps.h"
#include <Arduino.h>
#include <string.h>

volatile bool g_usb_files_owns_serial = false;
extern "C" {
volatile int g_meshcore_http_ota_display_active = 0;
volatile uint8_t g_meshcore_http_ota_display_pct = 0;
char g_meshcore_http_ota_display_line[28] = {0};
}
const char* g_ui_stall_tag = "";
uint16_t g_ui_stall_max = 0;
void stallLog(const char*, uint32_t) {}

void UITask::begin(DisplayDriver* display, SensorManager* sensors, NodePrefs* node_prefs) {
  _display = display;
  _sensors = sensors;
  _node_prefs = node_prefs;
  _touch.begin();
  _next_refresh = 0;
  _painted = false;
}

void UITask::drawLine(int idx, int x, int y, int size, ColorVal color, const char* text) {
  if (!_display || !text) return;
  if (idx >= 0 && idx < 8 && strcmp(_drawn[idx], text) == 0 && _painted) return;
  _display->setTextSize(size);
  const int h = 8 * size + 2;
  _display->setColor(0x0000);
  _display->fillRect(0, y, _display->width(), h);
  _display->setColor(color);
  _display->setCursor(x, y);
  _display->print(text);
  if (idx >= 0 && idx < 8) {
    strncpy(_drawn[idx], text, sizeof(_drawn[idx]) - 1);
    _drawn[idx][sizeof(_drawn[idx]) - 1] = 0;
  }
}

void UITask::showAlert(const char* text, int duration_millis) {
  if (!text) return;
  strncpy(_alert, text, sizeof(_alert) - 1);
  _alert[sizeof(_alert) - 1] = 0;
  _alert_expiry = millis() + (unsigned long)duration_millis;
  _next_refresh = 0;
}

void UITask::msgRead(int msgcount) { _msgcount = msgcount; }

void UITask::newMsg(uint8_t, const char* from_name, const char* text, int msgcount) {
  _msgcount = msgcount;
  strncpy(_last_from, from_name ? from_name : "", sizeof(_last_from) - 1);
  _last_from[sizeof(_last_from) - 1] = 0;
  strncpy(_last_text, text ? text : "", sizeof(_last_text) - 1);
  _last_text[sizeof(_last_text) - 1] = 0;
  _next_refresh = 0;
}

void UITask::notify(UIEventType) { _next_refresh = 0; }

void UITask::loop() {
  const unsigned long now = millis();

#ifdef PIN_USER_BTN
  static bool prev_btn = false;
  const bool btn = digitalRead(PIN_USER_BTN) == LOW;
  if (btn && !prev_btn && _display) {
    if (_display->isOn()) {
      _display->turnOff();
      _screen_off = true;
    } else {
      _display->turnOn();
      _screen_off = false;
      _painted = false;
      _next_refresh = 0;
    }
  }
  prev_btn = btn;
#endif

  if (!_touch.ready() && (long)(now - _next_touch_retry) >= 0) {
    _touch.begin();
    _next_touch_retry = now + 2000;
  }

  uint16_t x = 0, y = 0;
  _touching = _touch.read(&x, &y);
  if (_touching) {
    _touch_x = x;
    _touch_y = y;
    if (_screen_off && _display) {
      _display->turnOn();
      _screen_off = false;
      _painted = false;
    }
    _next_refresh = 0;
  }

  if (_screen_off || !_display) return;
  if ((long)(now - _next_refresh) < 0) return;
  _next_refresh = now + 500;

  if (!_painted) {
    _display->startFrame((ColorVal)0x0000);
    memset(_drawn, 0, sizeof(_drawn));
  }

  drawLine(0, 8, 8, 2, 0x07E0, "WADAMESH TAP V1");
  drawLine(1, 8, 36, 1, 0xFFFF,
           _node_prefs && _node_prefs->node_name[0] ? _node_prefs->node_name : "TAP V1");

  char line[48];
  snprintf(line, sizeof line, "BLE %s  msgs %d", hasConnection() ? "up" : "adv", _msgcount);
  drawLine(2, 8, 52, 1, 0xFFFF, line);

  snprintf(line, sizeof line, "batt %u mV", (unsigned)getBattMilliVolts());
  drawLine(3, 8, 66, 1, 0xFFFF, line);

  if (_sensors) {
    auto* loc = _sensors->getLocationProvider();
    auto* gps = static_cast<RakTapV1Gps*>(loc);
    if (!_sensors->isGPSDetected()) {
      snprintf(line, sizeof line, "gps none");
    } else if (loc && loc->isValid()) {
      snprintf(line, sizeof line, "gps %ld %ld s%ld",
               loc->getLatitude(), loc->getLongitude(),
               gps ? gps->sats() : loc->satellitesCount());
    } else if (loc && loc->isActive()) {
      if (gps && gps->pvtSeen()) {
        snprintf(line, sizeof line, "gps search s%ld f%u",
                 gps->sats(), (unsigned)gps->fixType());
      } else {
        snprintf(line, sizeof line, "gps search no pvt");
      }
    } else {
      snprintf(line, sizeof line, "gps off");
    }
    drawLine(4, 8, 80, 1, 0xFFFF, line);
  }

  snprintf(line, sizeof line, "touch %s %s %u,%u",
           _touch.ready() ? "ok" : "none", _touch.busName(),
           (unsigned)_touch_x, (unsigned)_touch_y);
  drawLine(5, 8, 94, 1, 0xFFFF, line);

  if (_last_from[0]) {
    drawLine(6, 8, 118, 1, 0xFFFF, _last_from);
    drawLine(7, 8, 132, 1, 0xFFFF, _last_text);
  }

  if (_alert[0] && (long)(now - _alert_expiry) < 0) {
    _display->setTextSize(1);
    _display->setColor(0xFFE0);
    _display->setCursor(8, 210);
    _display->print(_alert);
  } else {
    _alert[0] = 0;
  }
  _painted = true;
  _display->endFrame();
}
