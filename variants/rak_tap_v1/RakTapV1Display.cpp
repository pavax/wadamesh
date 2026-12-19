// SPDX-License-Identifier: GPL-3.0-or-later
#include "RakTapV1Display.h"
#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>

#ifndef PIN_TFT_SCLK
  #define PIN_TFT_SCLK 3
#endif
#ifndef PIN_TFT_MOSI
  #define PIN_TFT_MOSI 30
#endif
#ifndef PIN_TFT_MISO
  #define PIN_TFT_MISO 29
#endif
#ifndef PIN_TFT_CS
  #define PIN_TFT_CS 26
#endif
#ifndef PIN_TFT_DC
  #define PIN_TFT_DC 4
#endif
#ifndef PIN_TFT_RST
  #define PIN_TFT_RST -1
#endif
#ifndef PIN_TFT_BL
  #define PIN_TFT_BL 21
#endif

RakTapV1Display::RakTapV1Display()
  : DisplayDriver(320, 240),
    _spi(nullptr),
    _tft(nullptr),
    _isOn(false),
    _color(0xFFFF) {}

bool RakTapV1Display::begin() {
  if (_isOn) return true;

  pinMode(PIN_3V3_EN, OUTPUT);
  digitalWrite(PIN_3V3_EN, HIGH);
  delay(20);

  pinMode(PIN_TFT_BL, OUTPUT);
  digitalWrite(PIN_TFT_BL, HIGH);

  if (!_spi) _spi = new SPIClass(NRF_SPIM2, PIN_TFT_MISO, PIN_TFT_SCLK, PIN_TFT_MOSI);
  if (!_tft) _tft = new Adafruit_ST7789(_spi, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);
  _spi->begin();
  _tft->init(240, 320);
  _tft->setRotation(1);  // landscape 320x240
  _tft->fillScreen(ST77XX_BLACK);
  setLogicalSize(_tft->width(), _tft->height());
  _isOn = true;
  Serial.printf("[TFT] TAP V1 ST7789 %dx%d\n", _tft->width(), _tft->height());
  return true;
}

void RakTapV1Display::turnOn() {
  if (_isOn) return;
  digitalWrite(PIN_TFT_BL, HIGH);
  _isOn = true;
}

void RakTapV1Display::turnOff() {
  if (!_isOn) return;
  digitalWrite(PIN_TFT_BL, LOW);
  _isOn = false;
}

void RakTapV1Display::clear() { if (_tft) _tft->fillScreen(ST77XX_BLACK); }
void RakTapV1Display::startFrame(ColorVal bkg) { if (_tft) _tft->fillScreen(bkg); }
void RakTapV1Display::setTextSize(int sz) { if (_tft) _tft->setTextSize(sz); }
void RakTapV1Display::setColor(ColorVal c) {
  _color = c;
  if (_tft) _tft->setTextColor(_color);
}
void RakTapV1Display::setCursor(int x, int y) { if (_tft) _tft->setCursor(x, y); }
void RakTapV1Display::print(const char* str) { if (_tft) _tft->print(str); }
void RakTapV1Display::fillRect(int x, int y, int w, int h) { if (_tft) _tft->fillRect(x, y, w, h, _color); }
void RakTapV1Display::drawRect(int x, int y, int w, int h) { if (_tft) _tft->drawRect(x, y, w, h, _color); }
void RakTapV1Display::drawXbm(int x, int y, const uint8_t* bits, int w, int h) {
  if (_tft) _tft->drawXBitmap(x, y, bits, w, h, _color);
}
uint16_t RakTapV1Display::getTextWidth(const char* str) {
  if (!_tft) return 0;
  int16_t x1, y1;
  uint16_t w, h;
  _tft->getTextBounds(str, 0, 0, &x1, &y1, &w, &h);
  return w;
}
void RakTapV1Display::endFrame() {}

void RakTapV1Display::writePixelsRGB565(int x, int y, int w, int h, const uint16_t* pixels) {
  if (!_isOn || !_tft || !pixels || w <= 0 || h <= 0) return;
  _tft->drawRGBBitmap(x, y, pixels, w, h);
}

void RakTapV1Display::setDisplayRotation(uint8_t r) {
  if (!_tft) return;
  _tft->setRotation(r & 3);
  setLogicalSize(_tft->width(), _tft->height());
}
