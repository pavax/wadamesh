// SPDX-License-Identifier: GPL-3.0-or-later
#include "RakTapV1UITask.h"
#include "RakTapV1Gps.h"
#include "RakTapV1Display.h"
#include <Arduino.h>
#include <string.h>
#include <unistd.h>
#include <malloc.h>

extern "C" void* sbrk(int incr);
extern unsigned char __HeapLimit[];
#if defined(RAK_TAP_V1_MIN_LVGL)
#include <lvgl.h>
#endif

volatile bool g_usb_files_owns_serial = false;
extern "C" {
volatile int g_meshcore_http_ota_display_active = 0;
volatile uint8_t g_meshcore_http_ota_display_pct = 0;
char g_meshcore_http_ota_display_line[28] = {0};
}
const char* g_ui_stall_tag = "";
uint16_t g_ui_stall_max = 0;
void stallLog(const char*, uint32_t) {}

#if defined(RAK_TAP_V1_MIN_LVGL)
static constexpr int kLvglBufLines = 10;
static lv_color_t s_lvgl_buf[320 * kLvglBufLines];
static lv_disp_draw_buf_t s_draw_buf;
static lv_disp_drv_t s_disp_drv;
static lv_indev_drv_t s_indev_drv;
static UITask* s_ui = nullptr;
static lv_obj_t* s_status = nullptr;
static lv_obj_t* s_tap = nullptr;
static lv_obj_t* s_ram = nullptr;
static lv_obj_t* s_diag = nullptr;
static lv_obj_t* s_btn = nullptr;

static uint32_t freeRamBytes() {
  // The UI loop runs on a stack allocated from the heap, so a stack local
  // minus the current break underflows and prints as a huge unsigned value.
  // Free RAM is unclaimed space up to the heap limit, plus free malloc chunks.
  const uintptr_t heap_break = (uintptr_t)sbrk(0);
  const uintptr_t heap_limit = (uintptr_t)__HeapLimit;
  uint32_t free_bytes = 0;
  if (heap_limit > heap_break) free_bytes = (uint32_t)(heap_limit - heap_break);
  free_bytes += (uint32_t)mallinfo().fordblks;
  return free_bytes;
}

static void lvglFlush(lv_disp_drv_t* drv, const lv_area_t* area, lv_color_t* color) {
  auto* display = static_cast<RakTapV1Display*>(drv->user_data);
  const int w = area->x2 - area->x1 + 1;
  const int h = area->y2 - area->y1 + 1;
  if (display) display->writePixelsRGB565(area->x1, area->y1, w, h, (const uint16_t*)color);
  lv_disp_flush_ready(drv);
}

static void lvglTouch(lv_indev_drv_t* drv, lv_indev_data_t* data) {
  auto* ui = static_cast<UITask*>(drv->user_data);
  uint16_t x = 0, y = 0;
  bool down = false;
  // The panel is polled every UI loop and latched. LVGL only reads this latch,
  // so a short tap between LVGL timer runs is still reported as press, then
  // release, at the last finger point.
  if (ui) ui->readLatchedTouch(&x, &y, &down);
  data->point.x = (lv_coord_t)x;
  data->point.y = (lv_coord_t)y;
  data->state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void onTap(lv_event_t* e) {
  if (!s_ui) return;
  const lv_event_code_t code = lv_event_get_code(e);
  // PRESSED proves the mapped point hit the button. CLICKED is what increments
  // the tap count. The label follows both, so a press that never clicks is visible.
  if (code == LV_EVENT_PRESSED) s_ui->notePress();
  else if (code == LV_EVENT_CLICKED) s_ui->noteTap();
}
#endif

void UITask::begin(DisplayDriver* display, SensorManager* sensors, NodePrefs* node_prefs) {
  _display = display;
  _sensors = sensors;
  _node_prefs = node_prefs;
  _touch.begin();
  _next_refresh = 0;
  _painted = false;
#if defined(RAK_TAP_V1_MIN_LVGL)
  _lvgl_ok = beginLvgl();
  if (!_lvgl_ok) Serial.println("[LVGL] init failed, using status UI");
#endif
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
  _touching = false;
#if defined(RAK_TAP_V1_MIN_LVGL)
  if (_lvgl_ok && !_screen_off) {
    pollLvglTouch();
    _touching = _lvgl_touch_down;
    x = _lvgl_touch_x;
    y = _lvgl_touch_y;
  } else
#endif
  {
    _touching = _touch.read(&x, &y);
  }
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
#if defined(RAK_TAP_V1_MIN_LVGL)
  if (_lvgl_ok) {
    loopLvgl(now);
    return;
  }
#endif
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

#if defined(RAK_TAP_V1_MIN_LVGL)
bool UITask::beginLvgl() {
  if (!_display) return false;
  s_ui = this;
  lv_init();
  lv_disp_draw_buf_init(&s_draw_buf, s_lvgl_buf, nullptr, 320 * kLvglBufLines);

  lv_disp_drv_init(&s_disp_drv);
  s_disp_drv.hor_res = 320;
  s_disp_drv.ver_res = 240;
  s_disp_drv.flush_cb = lvglFlush;
  s_disp_drv.draw_buf = &s_draw_buf;
  s_disp_drv.user_data = _display;
  if (!lv_disp_drv_register(&s_disp_drv)) return false;

  lv_indev_drv_init(&s_indev_drv);
  s_indev_drv.type = LV_INDEV_TYPE_POINTER;
  s_indev_drv.read_cb = lvglTouch;
  s_indev_drv.user_data = this;
  if (!lv_indev_drv_register(&s_indev_drv)) return false;

  lv_obj_t* screen = lv_scr_act();
  lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
  // A scrollable screen cancels CLICKED when the finger moves a few pixels.
  lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t* title = lv_label_create(screen);
  lv_label_set_text(title, "WADAMESH TAP V1 LVGL");
  lv_obj_set_style_text_color(title, lv_color_hex(0x00FF66), 0);
  lv_obj_align(title, LV_ALIGN_TOP_LEFT, 8, 8);

  s_status = lv_label_create(screen);
  lv_obj_set_style_text_color(s_status, lv_color_white(), 0);
  lv_obj_align(s_status, LV_ALIGN_TOP_LEFT, 8, 36);

  s_ram = lv_label_create(screen);
  lv_obj_set_style_text_color(s_ram, lv_color_white(), 0);
  lv_obj_align(s_ram, LV_ALIGN_TOP_LEFT, 8, 60);

  s_diag = lv_label_create(screen);
  lv_obj_set_style_text_color(s_diag, lv_color_hex(0xFFE066), 0);
  lv_obj_align(s_diag, LV_ALIGN_TOP_LEFT, 8, 82);
  lv_label_set_text(s_diag, "raw --,-- map --,--\ndn 0 indev 0 press 0 click 0");

  s_btn = lv_btn_create(screen);
  lv_obj_set_size(s_btn, 180, 48);
  lv_obj_align(s_btn, LV_ALIGN_CENTER, 0, 36);
  lv_obj_add_flag(s_btn, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(s_btn, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(s_btn, onTap, LV_EVENT_PRESSED, nullptr);
  lv_obj_add_event_cb(s_btn, onTap, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* btn = s_btn;
  s_tap = lv_label_create(btn);
  lv_label_set_text(s_tap, "Tap me");
  lv_obj_clear_flag(s_tap, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_center(s_tap);

  _lvgl_tick_ms = millis();
  refreshLvglStatus();
  Serial.printf("[LVGL] ready buf %d lines, free %lu\n", kLvglBufLines, (unsigned long)freeRamBytes());
  return true;
}

void UITask::notePress() {
  _btn_press_count++;
  if (s_tap && _tap_count == 0) lv_label_set_text(s_tap, "Press");
  refreshTouchDiag();
}

void UITask::noteTap() {
  _tap_count++;
  _btn_click_count++;
  if (!s_tap) return;
  char text[24];
  snprintf(text, sizeof text, "Tapped %d", _tap_count);
  lv_label_set_text(s_tap, text);
  refreshTouchDiag();
}

void UITask::refreshLvglStatus() {
  if (!s_status || !s_ram) return;
  char line[48];
  snprintf(line, sizeof line, "batt %u mV", (unsigned)getBattMilliVolts());
  lv_label_set_text(s_status, line);
  snprintf(line, sizeof line, "free RAM %lu", (unsigned long)freeRamBytes());
  lv_label_set_text(s_ram, line);
  // Status labels use the same 10-line buffer. Redraw the button with them so a
  // missed partial flush cannot leave the tap target stale.
  if (s_tap) lv_obj_invalidate(lv_obj_get_parent(s_tap));
  refreshTouchDiag();
}

void UITask::refreshTouchDiag() {
  if (!s_diag) return;
  char line[72];
  snprintf(line, sizeof line, "raw %u,%u map %u,%u\ndn %d indev %d press %d click %d",
           (unsigned)_lvgl_raw_x, (unsigned)_lvgl_raw_y,
           (unsigned)_lvgl_touch_x, (unsigned)_lvgl_touch_y,
           _lvgl_press_seen ? 1 : 0, _lvgl_indev_press ? 1 : 0,
           _btn_press_count, _btn_click_count);
  lv_label_set_text(s_diag, line);
}

void UITask::pollLvglTouch() {
  uint16_t x = 0, y = 0, raw_x = 0, raw_y = 0;
  const int sample = _touch.sample(&x, &y, &raw_x, &raw_y);
  _lvgl_sample = sample;
  if (sample == 1) {
    if (!_lvgl_touch_down) {
      Serial.printf("[LVGL] raw %u,%u map %u,%u\n",
                    (unsigned)raw_x, (unsigned)raw_y, (unsigned)x, (unsigned)y);
    }
    _lvgl_raw_x = raw_x;
    _lvgl_raw_y = raw_y;
    _lvgl_touch_x = x;
    _lvgl_touch_y = y;
    _lvgl_touch_down = true;
    _lvgl_touch_seen = true;
    _lvgl_press_seen = true;
    _lvgl_touch_up = 0;
    refreshTouchDiag();
  } else if (sample == 0) {
    // One empty sample can be a controller glitch. Two in a row is a release.
    if (_lvgl_touch_up < 2) _lvgl_touch_up++;
    if (_lvgl_touch_up >= 2) _lvgl_touch_down = false;
  }
  // sample < 0 is an I2C failure. Keep the previous finger state.
}

void UITask::readLatchedTouch(uint16_t* x, uint16_t* y, bool* down) {
  if (x) *x = _lvgl_touch_x;
  if (y) *y = _lvgl_touch_y;
  // A tap that ended before this LVGL read is still reported as one press.
  // The following read releases at the same point.
  const bool pressed = _lvgl_touch_down || _lvgl_touch_seen;
  if (down) *down = pressed;
  if (pressed) {
    _lvgl_touch_seen = false;
    _lvgl_indev_press = true;
  }
}

void UITask::loopLvgl(unsigned long now) {
  const uint32_t elapsed = (uint32_t)(now - _lvgl_tick_ms);
  if (elapsed > 0) {
    lv_tick_inc(elapsed);
    _lvgl_tick_ms = now;
  }
  if ((long)(now - _lvgl_status_ms) >= 0) {
    _lvgl_status_ms = now + 1000;
    refreshLvglStatus();
    Serial.printf("[LVGL] free RAM %lu taps %d\n", (unsigned long)freeRamBytes(), _tap_count);
  }
  lv_timer_handler();
  // Indev reads happen inside the timer handler. Refresh after that so the
  // photo can show whether LVGL itself saw the press.
  refreshTouchDiag();
}
#endif
