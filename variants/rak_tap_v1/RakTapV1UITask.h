// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "AbstractUITask.h"
#include "NodePrefs.h"
#include <helpers/ui/DisplayDriver.h>
#include <helpers/SensorManager.h>
#include "RakTapV1Touch.h"

class UITask : public AbstractUITask {
  DisplayDriver* _display;
  SensorManager* _sensors;
  NodePrefs* _node_prefs;
  RakTapV1Touch _touch;
  unsigned long _next_refresh;
  unsigned long _next_touch_retry;
  unsigned long _alert_expiry;
  char _alert[80];
  char _last_from[24];
  char _last_text[64];
  int _msgcount;
  bool _screen_off;
  uint16_t _touch_x;
  uint16_t _touch_y;
  bool _touching;
  bool _painted;
  char _drawn[8][48];
#if defined(RAK_TAP_V1_MIN_LVGL)
  bool _lvgl_ok;
  unsigned long _lvgl_tick_ms;
  unsigned long _lvgl_status_ms;
  int _tap_count;
  uint16_t _lvgl_touch_x;
  uint16_t _lvgl_touch_y;
  uint16_t _lvgl_raw_x;
  uint16_t _lvgl_raw_y;
  bool _lvgl_touch_down;
  bool _lvgl_touch_seen;
  bool _lvgl_press_seen;
  bool _lvgl_indev_press;
  uint8_t _lvgl_touch_up;
  int _lvgl_sample;
  int _btn_press_count;
  int _btn_click_count;
#endif

public:
  UITask(mesh::MainBoard* board, BaseSerialInterface* serial)
    : AbstractUITask(board, serial),
      _display(nullptr), _sensors(nullptr), _node_prefs(nullptr),
      _next_refresh(0), _next_touch_retry(0), _alert_expiry(0), _msgcount(0),
      _screen_off(false), _touch_x(0), _touch_y(0), _touching(false), _painted(false)
#if defined(RAK_TAP_V1_MIN_LVGL)
      , _lvgl_ok(false), _lvgl_tick_ms(0), _lvgl_status_ms(0), _tap_count(0),
      _lvgl_touch_x(0), _lvgl_touch_y(0), _lvgl_raw_x(0), _lvgl_raw_y(0),
      _lvgl_touch_down(false), _lvgl_touch_seen(false), _lvgl_press_seen(false), _lvgl_indev_press(false),
      _lvgl_touch_up(0), _lvgl_sample(0), _btn_press_count(0), _btn_click_count(0)
#endif
      {
    memset(_drawn, 0, sizeof(_drawn));
    _alert[0] = 0;
    _last_from[0] = 0;
    _last_text[0] = 0;
  }

  void begin(DisplayDriver* display, SensorManager* sensors, NodePrefs* node_prefs);
  void showAlert(const char* text, int duration_millis);
  bool isScreenOff() const { return _screen_off; }

  void msgRead(int msgcount) override;
  void newMsg(uint8_t path_len, const char* from_name, const char* text, int msgcount) override;
  void notify(UIEventType t = UIEventType::none) override;
  void loop() override;
  void drawLine(int idx, int x, int y, int size, ColorVal color, const char* text);
#if defined(RAK_TAP_V1_MIN_LVGL)
  bool beginLvgl();
  void loopLvgl(unsigned long now);
  void refreshLvglStatus();
  void noteTap();
  void notePress();
  void pollLvglTouch();
  void readLatchedTouch(uint16_t* x, uint16_t* y, bool* down);
  void refreshTouchDiag();
#endif
};
