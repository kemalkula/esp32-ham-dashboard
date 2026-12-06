// =====================================================================
//  board.h — Waveshare ESP32-S3-Touch-LCD-4.3 donanım katmanı
//
//  Pin haritası kaynağı (2026-12-04'te kontrol edildi):
//   github.com/waveshareteam/ESP32-S3-Touch-LCD-4.3
//     examples/Arduino/examples/08_DrawColorBar/waveshare_lcd_port.h
//     .../ESP32_Display_Panel/src/board/supported/waveshare/
//         BOARD_WAVESHARE_ESP32_S3_TOUCH_LCD_4_3.h
//     examples/Arduino/examples/03_SD_Test, 02_RS485_Test, 06_TWAItransmit
//   CH422G register adresleri: github.com/esp-arduino-libs/ESP32_IO_Expander
//     src/port/esp_io_expander_ch422g.c
// =====================================================================
#pragma once
#include <Arduino.h>

// ---- Ortak I2C (GT911 dokunmatik + CH422G IO genişletici) ----
#define PIN_I2C_SDA     8
#define PIN_I2C_SCL     9
#define PIN_TOUCH_INT   4      // GT911 INT (adres seçimi için reset sırasında sürülür)

// ---- CH422G: klasik tek adresli bir I2C cihazı değildir; her "register"
//      ayrı bir 7-bit adres gibi davranır. ----
#define CH422G_ADDR_WR_SET  0x24   // sistem ayarı (bit0 IO_OE = IO0-7 çıkış)
#define CH422G_ADDR_WR_IO   0x38   // IO0-IO7 çıkış değeri
#define CH422G_ADDR_RD_IO   0x26   // IO0-IO7 giriş değeri

// CH422G EXIO bitleri (Waveshare örnekleri)
#define EXIO_TP_RST     1      // GT911 reset
#define EXIO_LCD_BL     2      // arka ışık (aç/kapa, PWM yok)
#define EXIO_LCD_RST    3      // LCD reset
#define EXIO_SD_CS      4      // TF kart CS
#define EXIO_USB_SEL    5      // LOW: GPIO19/20 = USB, HIGH: GPIO19/20 = CAN

// ---- RGB panel (ST7262, 800x480, 16 bit RGB565) ----
#define LCD_W           800
#define LCD_H           480
#define PIN_LCD_DE      5
#define PIN_LCD_VSYNC   3
#define PIN_LCD_HSYNC   46
#define PIN_LCD_PCLK    7
// DATA0-4 = B0-B4, DATA5-10 = G0-G5, DATA11-15 = R0-R4
#define PIN_LCD_B0 14
#define PIN_LCD_B1 38
#define PIN_LCD_B2 18
#define PIN_LCD_B3 17
#define PIN_LCD_B4 10
#define PIN_LCD_G0 39
#define PIN_LCD_G1 0
#define PIN_LCD_G2 45
#define PIN_LCD_G3 48
#define PIN_LCD_G4 47
#define PIN_LCD_G5 21
#define PIN_LCD_R0 1
#define PIN_LCD_R1 2
#define PIN_LCD_R2 42
#define PIN_LCD_R3 41
#define PIN_LCD_R4 40
// Zamanlama (resmi örnek): HPW 4, HBP 8, HFP 8, VPW 4, VBP 8, VFP 8, PCLK aktif-negatif
#define LCD_HSYNC_PW 4
#define LCD_HSYNC_BP 8
#define LCD_HSYNC_FP 8
#define LCD_VSYNC_PW 4
#define LCD_VSYNC_BP 8
#define LCD_VSYNC_FP 8
#define LCD_PCLK_ACTIVE_NEG 1

// ---- Bu sürümde kullanılmayan ama belgelenen pinler ----
#define PIN_SD_MOSI     11
#define PIN_SD_CLK      12
#define PIN_SD_MISO     13
#define PIN_RS485_RX    15
#define PIN_RS485_TX    16
#define PIN_CAN_RX      19     // USB_SEL=HIGH iken
#define PIN_CAN_TX      20

bool boardInit();                    // I2C, CH422G, ekran, dokunmatik
bool boardSetBacklight(bool on);     // false: CH422G I2C yazımı başarısız
bool boardLvglInit();                // LVGL sürücülerini kaydeder; tampon yoksa false
