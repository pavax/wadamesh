# WisMesh TAP V1 bring-up

nRF52840 / RAK4631 target. Pins are WisBlock / RAK4631, not TAP V2 ESP32-S3.

| Function | Pins |
|---|---|
| LoRa SX1262 | NSS 42, SCK 43, MOSI 44, MISO 45, BUSY 46, DIO1 47, RESET 38, POWER 37 |
| ST7789 | SCK 3, MOSI 30, MISO 29, CS 26, DC 4, BL 21, RST none |
| FT6336U | Probe I2C1 Wire 13/14, then I2C2 Wire1 24/25; INT 10; addr 0x38 |
| RAK12500 | I2C1 SDA 13, SCL 14, addr 0x42; 3V3_S on pin 34. Detect leaves the receiver on; status shows `gps none`, `gps search`, or a fix. |
| Housing button | GPIO 9 (`PIN_USER_BTN`) |

Build: `pio run -e rak_tap_v1_companion_radio_touch`

First compile on this branch: success. RAM 29.9% (70408 / 235520), flash 51.5% (419396 / 815104).

The default screen is a minimal LVGL UI: title, battery, free RAM, and a tap button. It uses a 320x10 draw buffer, not a full framebuffer. The previous status UI remains in the source and is used if LVGL init fails. The ESP32 wadamesh UI is not ported.

The status UI paints once, then updates only changed lines. A full-screen clear every 500 ms made the panel blink.

Boot GPS detect used to stop the receiver unless `gps_enabled` was reapplied. wadamesh never reapplied that pref, and the default is 0, so the status stayed `gps off` even when the RAK12500 answered on I2C.

After GPS stayed on, touch reads and GPS fixes both stalled. The GNSS library uses I2C repeated starts on nRF52, on the same Wire bus as the FT6336U, and the status UI polled the fix with a long default wait. Touch reads end with a STOP. GPS init, repeated-start I2C, NAV-PVT poll, and `gnssFixOK` match meshcore-wismesh-tap. The status line also shows satellites and fix type while searching.
