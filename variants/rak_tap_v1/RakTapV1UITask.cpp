// SPDX-License-Identifier: GPL-3.0-or-later
#include "RakTapV1UITask.h"
#include <Arduino.h>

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
    }
    _next_refresh = 0;
  }

  if (_screen_off || !_display) return;
  if ((long)(now - _next_refresh) < 0) return;
  _next_refresh = now + 500;

  _display->startFrame((ColorVal)0x0000);
  _display->setTextSize(2);
  _display->setColor(0x07E0);
  _display->setCursor(8, 8);
  _display->print("WADAMESH TAP V1");

  _display->setTextSize(1);
  _display->setColor(0xFFFF);
  _display->setCursor(8, 36);
  _display->print(_node_prefs && _node_prefs->node_name[0] ? _node_prefs->node_name : "TAP V1");

  char line[48];
  snprintf(line, sizeof line, "BLE %s  msgs %d", hasConnection() ? "up" : "adv", _msgcount);
  _display->setCursor(8, 52);
  _display->print(line);

  const uint16_t mv = getBattMilliVolts();
  snprintf(line, sizeof line, "batt %u mV", (unsigned)mv);
  _display->setCursor(8, 66);
  _display->print(line);

  if (_sensors) {
    auto* loc = _sensors->getLocationProvider();
    if (loc && loc->isValid()) {
      snprintf(line, sizeof line, "gps %ld %ld", loc->getLatitude(), loc->getLongitude());
    } else {
      snprintf(line, sizeof line, "gps %s", (loc && loc->isActive()) ? "search" : "off");
    }
    _display->setCursor(8, 80);
    _display->print(line);
  }

  snprintf(line, sizeof line, "touch %s %s %u,%u",
           _touch.ready() ? "ok" : "none", _touch.busName(),
           (unsigned)_touch_x, (unsigned)_touch_y);
  _display->setCursor(8, 94);
  _display->print(line);

  if (_last_from[0]) {
    _display->setCursor(8, 118);
    _display->print(_last_from);
    _display->setCursor(8, 132);
    _display->print(_last_text);
  }

  if (_alert[0] && (long)(now - _alert_expiry) < 0) {
    _display->setColor(0xFFE0);
    _display->setCursor(8, 210);
    _display->print(_alert);
  } else {
    _alert[0] = 0;
  }
  _display->endFrame();
}
