// Kodeck library, version 0.2.0 (alpha)
//
// Everything a Kodeck program needs, behind one object called `kodeck`:
//
//   #include <Kodeck.h>
//
//   void setup() {
//     kodeck.begin();                       // screen, buttons, stick, touch, sound
//   }
//
//   void loop() {
//     kodeck.screen.fillScreen(BLACK);      // draw the next picture...
//     kodeck.screen.fillCircle(160, 120, 20, ORANGE);
//     kodeck.show();                        // ...show it, wait for the next frame, read the controls
//   }
//
// What is inside:
//   kodeck.screen      a 320 x 240 picture in memory; all LovyanGFX drawing functions work on it
//   kodeck.show()      sends the picture to the display (about 30 times per second)
//   kodeck.pressed(BUTTON_A), kodeck.held(BUTTON_A), kodeck.released(BUTTON_A)
//   kodeck.stick.x, kodeck.stick.y          from -100 to 100 (y grows downwards, like the screen)
//   kodeck.touch.count, kodeck.touch.x, kodeck.touch.y
//   kodeck.sound.beep(880, 100)             tone 880 Hz for 100 ms
//   kodeck.sound.slide(1600, 400, 120)      tone that slides from 1600 to 400 Hz
//   kodeck.sound.noise(300)                 explosion-like noise
//   kodeck.save("best", score), kodeck.load("best")      numbers that survive switching off
//   kodeck.battery.percent(), kodeck.battery.usb()
//   kodeck.card.readText("/kodeck/notes.txt")  files on the microSD card (see KodeckCard.h)
//   kodeck.radio       messages to other consoles nearby, without a router (see KodeckRadio.h)
//
// Board settings in the Arduino IDE: "ESP32S3 Dev Module", PSRAM: "OPI PSRAM",
// Flash Size: "16MB", USB CDC On Boot: "Enabled".
//
// Open source under the MIT licence (see LICENSE). https://kodeck.tech
#pragma once

#include <Arduino.h>
#include <LovyanGFX.hpp>

#include "KodeckCard.h"
#include "KodeckConfig.h"
#include "KodeckRadio.h"

// ---------- Colours (RGB565) ----------
static constexpr uint16_t BLACK    = 0x0000;
static constexpr uint16_t WHITE    = 0xFFFF;
static constexpr uint16_t GREY     = 0x8410;
static constexpr uint16_t DARKGREY = 0x39E7;
static constexpr uint16_t RED      = 0xF800;
static constexpr uint16_t GREEN    = 0x07E0;
static constexpr uint16_t BLUE     = 0x001F;
static constexpr uint16_t NAVY     = 0x0010;
static constexpr uint16_t CYAN     = 0x5E5D;  // the light blue of kodeck.tech
static constexpr uint16_t YELLOW   = 0xF628;
static constexpr uint16_t ORANGE   = 0xFB82;  // the Kodeck orange
static constexpr uint16_t PURPLE   = 0xA01F;
static constexpr uint16_t PINK     = 0xFB56;

// ---------- Buttons ----------
// As on the console: A, B, X and Y in a diamond like an Xbox pad (Y top, B right,
// A bottom, X left), and L and R on the top edge.
enum KodeckButton : uint8_t {
  BUTTON_A = 0,
  BUTTON_B,
  BUTTON_Y,
  BUTTON_X,
  BUTTON_L,
  BUTTON_R,
  BUTTON_COUNT,
  BUTTON_START = BUTTON_Y,   // older names from the test bench, still accepted
  BUTTON_SELECT = BUTTON_X
};

// ---------- Display ----------
class KodeckDisplay : public lgfx::LGFX_Device {
 public:
  KodeckDisplay();

 private:
  lgfx::Panel_ILI9341 _panel;
  lgfx::Bus_SPI _bus;
  lgfx::Light_PWM _light;
};

// ---------- Stick ----------
struct KodeckStick {
  int x = 0;  // -100 (left) ... 0 ... 100 (right)
  int y = 0;  // -100 (up)   ... 0 ... 100 (down)

  bool left() const { return x < -50; }
  bool right() const { return x > 50; }
  bool up() const { return y < -50; }
  bool down() const { return y > 50; }
  bool centered() const { return x == 0 && y == 0; }
};

// ---------- Touch ----------
class KodeckTouch {
 public:
  int count = 0;      // how many fingers touch the screen: 0, 1 or 2
  int x = 0, y = 0;   // first finger, in screen pixels
  int x2 = 0, y2 = 0; // second finger

  bool touched() const { return count > 0; }
  bool ok() const { return _ok; }  // false: no touch controller answered

  bool begin(int width, int height);
  void update();

 private:
  bool readRegs(uint8_t reg, uint8_t* buf, int n);
  void map(int rx, int ry, int& sx, int& sy) const;
  bool _ok = false;
  int _w = 320, _h = 240;
};

// ---------- Sound ----------
class KodeckSound {
 public:
  bool begin();
  void beep(float freq, int ms, float volume = 0.5f);
  void slide(float fromFreq, float toFreq, int ms, float volume = 0.5f);
  void noise(int ms, float volume = 0.5f);
  void stop();                     // silence everything that is playing
  void mute(bool on);              // true: no sound until mute(false)
  bool muted() const { return _muted; }
  void setVolume(float volume);    // whole console, 0 ... 1
  bool ok() const { return _ok; }

 private:
  void play(uint8_t wave, float f0, float f1, int ms, float volume);
  bool _ok = false;
  bool _muted = false;
};

// ---------- Battery ----------
class KodeckBattery {
 public:
  float volts() const;   // battery voltage, for example 3.92
  int percent() const;   // approximate charge, 0 ... 100 (not exact while charging)
  bool usb() const;      // true: a USB cable gives power and the battery charges
};

// ---------- The console ----------
class Kodeck {
 public:
  Kodeck();

  KodeckDisplay lcd;      // the real display; draw on `screen` instead
  LGFX_Sprite screen;     // the picture for the next frame, 320 x 240
  KodeckStick stick;
  KodeckTouch touch;
  KodeckSound sound;
  KodeckBattery battery;
  KodeckRadio radio;
  KodeckCard card;

  static constexpr int WIDTH = 320;
  static constexpr int HEIGHT = 240;

  bool begin();           // call once in setup(); do not touch the stick while it starts
  void show();            // show the picture, wait for the next frame, read the controls
  void update();          // read the controls without showing a picture (show() does this)

  bool pressed(KodeckButton b) const;   // pressed since the last frame
  bool held(KodeckButton b) const;      // being held down now
  bool released(KodeckButton b) const;  // let go since the last frame

  void setFps(int fps);                 // frames per second, 1 ... 60 (default 30)
  float fps() const { return _fps; }    // measured frames per second
  uint32_t frame() const { return _frame; }  // frames shown since begin()

  void brightness(uint8_t level);       // 0 (dark) ... 255 (brightest)

  void save(const char* key, int32_t value);        // key: up to 15 letters
  int32_t load(const char* key, int32_t fallback = 0);

 private:
  void readStick();
  uint8_t _now = 0, _prev = 0;
  uint32_t _frameMs = 33;
  uint32_t _lastFrame = 0;
  uint32_t _frame = 0;
  float _fps = 0;
  uint8_t _brightness = 200;
  bool _begun = false;
};

extern Kodeck kodeck;
