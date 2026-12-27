# Kodeck library (alpha)

[![Compile examples](https://github.com/kodeckproject/kodeck-library/actions/workflows/compile.yml/badge.svg)](https://github.com/kodeckproject/kodeck-library/actions/workflows/compile.yml)

Library for Kodeck, a handheld ESP32-S3 console for learning to program. Screen, stick, buttons, touch, sound, battery, saving, memory card and console-to-console radio, behind one object called `kodeck`.

**Lessons:** [kodeck.tech/lessons](https://kodeck.tech/lessons/) explains examples 01–07 step by step, with a version of each program that runs in the browser.

```cpp
#include <Kodeck.h>

void setup() {
  kodeck.begin();
}

void loop() {
  kodeck.screen.fillScreen(BLACK);
  kodeck.screen.fillCircle(160 + kodeck.stick.x, 120 + kodeck.stick.y, 20, ORANGE);
  if (kodeck.pressed(BUTTON_A)) kodeck.sound.beep(880, 100);
  kodeck.show();
}
```

## Install

1. Arduino IDE 2, board package **esp32 by Espressif Systems** 3.3 or newer (4.0 also works).
2. Library Manager: install **LovyanGFX**.
3. Download the library (a version from [Releases](https://github.com/kodeckproject/kodeck-library/releases), or Code → Download ZIP for the newest code) and add it with Sketch → Include Library → Add .ZIP Library. You can also copy the folder to `Documents/Arduino/libraries/Kodeck`.
4. Tools: Board **ESP32S3 Dev Module**, PSRAM **OPI PSRAM**, Flash Size **16MB**, USB CDC On Boot **Enabled**.
5. File → Examples → Kodeck.

Do not touch the stick for the first second after switching on: its centre is measured then.

## Examples

| Example | What is built | What is learned |
|---|---|---|
| 00_HardwareCheck | Stick, buttons, touch, sound, battery and brightness on one screen | Start here: is everything working? |
| 01_FirstPixel | A ship flying left and right | Coordinates and colours |
| 02_StickShip | A ship that follows the stick, stars | Variables and the game loop |
| 03_ButtonsAndSound | Shots, a bomb, sound on/off | Conditions and events |
| 04_CatchStars | Catch falling stars with a basket | Collisions, score and counters |
| 05_EnemyWave | A wave of 24 enemies, faster every wave | Arrays, loops and random numbers |
| 06_HighScore | Dodge the blocks; the record survives switching off | Functions and saving data |
| 07_TouchDraw | Drawing with a finger, colour bar | Touch coordinates |
| 08_DuelForTwo | A duel between two consoles: shots fly over to the other screen | Sending messages over the radio |
| 09_RadioPing | Press A, the other console beeps in your colour | The smallest radio program |
| 10_PongForTwo | One ball, two screens, first to 7 | Handing over the game between consoles |
| 11_MemoryCard | Files on the card, notes, a picture from the card | Reading and writing files |

Testing on the hardware, in this order: 00 on one console, then 01–07, then 09 on two consoles (does the radio work?), then 08 and 10. Example 11 needs a FAT32 microSD card; it writes only into the `kodeck` folder, and only when you press A.

## What is in `kodeck`

| Call | What it does |
|---|---|
| `kodeck.begin()` | Starts everything; call once in `setup()` |
| `kodeck.screen` | The 320 × 240 picture; all LovyanGFX drawing functions work on it |
| `kodeck.show()` | Shows the picture, waits for the next frame (30 per second), reads the controls |
| `kodeck.pressed(BUTTON_A)` / `held` / `released` | Buttons: `BUTTON_A`, `BUTTON_B`, `BUTTON_X`, `BUTTON_Y` (a diamond like an Xbox pad: Y top, B right, A bottom, X left) and `BUTTON_L`, `BUTTON_R` on the top edge. The older names `BUTTON_START` (= Y) and `BUTTON_SELECT` (= X) still work |
| `kodeck.stick.x`, `kodeck.stick.y` | −100 … 100; y grows downwards like the screen; also `left()`, `right()`, `up()`, `down()` |
| `kodeck.touch.count`, `.x`, `.y`, `.x2`, `.y2` | Up to two fingers, in screen pixels |
| `kodeck.sound.beep(freq, ms)`, `slide(from, to, ms)`, `noise(ms)` | Sound effects, up to 4 at a time; `mute(true)`, `setVolume(0.6)` |
| `kodeck.save("best", n)`, `kodeck.load("best")` | Numbers that survive switching off |
| `kodeck.battery.volts()`, `percent()`, `usb()` | Battery and charger |
| `kodeck.brightness(0…255)`, `kodeck.setFps(n)`, `kodeck.fps()` | Screen brightness and frame rate |
| `kodeck.radio.begin("GAME")`, `send(msg)`, `receive(msg, &from)`, `players()` | Messages to other consoles nearby over ESP-NOW, no router needed |
| `kodeck.card.ok()`, `writeText(path, text)`, `appendText(path, text)`, `readText(path)` | Text files on the microSD card; folders are made for you |
| `kodeck.card.drawImage("/kodeck/title.png", x, y)`, `list(folder, names, max)`, `exists`, `remove` | Pictures (.png, .jpg, .bmp) onto `kodeck.screen`, lists of files |

Colours: `BLACK`, `WHITE`, `GREY`, `DARKGREY`, `RED`, `GREEN`, `BLUE`, `NAVY`, `CYAN`, `YELLOW`, `ORANGE`, `PURPLE`, `PINK`.

Pins and settings (colour inversion, stick axes, touch orientation) are in `src/KodeckConfig.h`. They are set for circuit board v0.5; the top of the file lists what is different on the first test bench (ESP32-S3-DevKitC-1).

## Status

Alpha. Version 0.2.0 has the settings for circuit board v0.5: the screen, stick, touch and buttons work on it. All examples compile with esp32 core 3.3.13 and 4.0.0; testing every example on the console is next. If your console has board v0.5, do not use version 0.1.0: its picture and stick are upside down there.

Memory card support (`kodeck.card`, example 11) is new in 0.2.0. It compiles, but has not been tested on hardware yet. The card shares the display's wires, so each card call briefly takes them over; use the card between levels or on a button press, not in every frame.

Every change is compiled automatically on both cores (see the badge at the top). Found a problem? Open an issue or write in the Kodeck Discord: https://discord.gg/yqZJzbS3y

## Licence

The Kodeck library, the examples and the test sketch are open source under the MIT licence (see `LICENSE`): use, change and share them freely, including in your own projects and products.

The design files of the Kodeck console itself (circuit board, case and assembly instructions) are not part of this repository; they come with the console.

https://kodeck.tech
