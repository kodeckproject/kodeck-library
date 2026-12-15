// Kodeck library: pins and settings.
//
// The test bench (ESP32-S3-DevKitC-1) and circuit board v0.5 use the same pins.
// If something on your console behaves differently (colours inverted, stick axes swapped,
// the touch point appears in the wrong place), change the settings at the end of this file.
#pragma once

#include <stdint.h>

namespace kd {

// ---------- Screen: ILI9341V, 320 x 240, SPI ----------
constexpr int PIN_LCD_SCK  = 12;
constexpr int PIN_LCD_MOSI = 11;
constexpr int PIN_LCD_MISO = 41;  // used only by the memory card
constexpr int PIN_LCD_CS   = 10;
constexpr int PIN_LCD_DC   = 13;
constexpr int PIN_LCD_RST  = 14;
constexpr int PIN_LCD_BL   = 21;  // backlight, PWM
constexpr int PIN_SD_CS    = 39;

// ---------- Touch: FT6336U, I2C ----------
constexpr int PIN_TOUCH_SDA = 3;
constexpr int PIN_TOUCH_SCL = 8;

// ---------- Stick: PSP-1000 type, two analog axes ----------
constexpr int PIN_STICK_X = 4;
constexpr int PIN_STICK_Y = 5;

// ---------- Buttons: to GND, internal pull-up ----------
// Diamond like an Xbox pad: Y top, B right, A bottom, X left. L and R on the top edge.
constexpr int PIN_BTN_A      = 17;
constexpr int PIN_BTN_B      = 18;
constexpr int PIN_BTN_Y      = 47;
constexpr int PIN_BTN_X      = 0;   // also BOOT: hold X while switching on to reach the bootloader
constexpr int PIN_BTN_L      = 42;
constexpr int PIN_BTN_R      = 16;
constexpr int PIN_BTN_START  = PIN_BTN_Y;  // older names, still accepted
constexpr int PIN_BTN_SELECT = PIN_BTN_X;

// ---------- Sound: MAX98357A, I2S ----------
constexpr int PIN_I2S_BCLK = 9;
constexpr int PIN_I2S_LRC  = 6;
constexpr int PIN_I2S_DIN  = 7;
constexpr int PIN_AMP_SD   = 15;  // HIGH: amplifier on, LOW: off

// ---------- Power ----------
constexpr int PIN_BAT_ADC = 1;  // battery voltage through a 100k/100k divider
constexpr int PIN_USB_ADC = 2;  // USB voltage through a 100k/100k divider

// ---------- Settings ----------
constexpr bool     LCD_INVERT      = true;      // colours look like a negative: false
constexpr bool     LCD_BGR         = false;     // red and blue swapped: true
constexpr uint8_t  LCD_ROTATION    = 3;         // board v0.5 is mounted rotated by 180 degrees; picture upside down: 1
constexpr uint32_t LCD_FREQ        = 40000000;  // 80000000 is faster, if the picture stays clean

constexpr uint8_t  TOUCH_ADDR      = 0x38;
constexpr uint32_t TOUCH_I2C_FREQ  = 100000;
constexpr bool     TOUCH_SWAP_XY   = true;
constexpr bool     TOUCH_INVERT_X  = false;  // follows the screen: turned with LCD_ROTATION
constexpr bool     TOUCH_INVERT_Y  = true;

constexpr bool     STICK_SWAP_XY   = false;
constexpr bool     STICK_INVERT_X  = true;   // board v0.5: stick mounted rotated by 180 degrees
constexpr bool     STICK_INVERT_Y  = true;
constexpr int      STICK_DEADZONE  = 15;  // percent

constexpr uint32_t AUDIO_RATE      = 22050;

}  // namespace kd
