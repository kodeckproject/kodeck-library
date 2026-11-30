// Example 0. Hardware check: is every part of the console working?
//
// Upload this first. The screen shows:
//   - the stick: a dot that follows it, and its numbers
//   - the six buttons: a box lights up while a button is held
//   - touch: a circle under every finger (up to two)
//   - battery voltage, charge and whether USB power is connected
//   - frames per second
// Sound: A beeps, B plays a slide, START plays noise. SELECT changes the brightness.
// If something does not respond, see the settings at the end of KodeckConfig.h.

#include <Kodeck.h>

const char* NAMES[BUTTON_COUNT] = {"A", "B", "START", "SELECT", "L", "R"};
const uint8_t LEVELS[] = {255, 180, 100, 40};
int level = 0;

void setup() {
  kodeck.begin();
}

void loop() {
  if (kodeck.pressed(BUTTON_A)) kodeck.sound.beep(880, 120);
  if (kodeck.pressed(BUTTON_B)) kodeck.sound.slide(300, 1500, 200);
  if (kodeck.pressed(BUTTON_START)) kodeck.sound.noise(250);
  if (kodeck.pressed(BUTTON_SELECT)) {
    level = (level + 1) % 4;
    kodeck.brightness(LEVELS[level]);
  }

  auto& g = kodeck.screen;
  g.fillScreen(NAVY);
  g.setTextColor(WHITE);
  g.drawString("Kodeck hardware check", 8, 6);
  g.setTextColor(GREY);
  g.setCursor(200, 6);
  g.printf("%4.1f fps", kodeck.fps());

  // Stick: a circle for the whole range, a dot for the position
  int cx = 70, cy = 110;
  g.drawCircle(cx, cy, 50, GREY);
  g.drawFastHLine(cx - 50, cy, 100, DARKGREY);
  g.drawFastVLine(cx, cy - 50, 100, DARKGREY);
  g.fillCircle(cx + kodeck.stick.x / 2, cy + kodeck.stick.y / 2, 6, ORANGE);
  g.setTextColor(WHITE);
  g.setCursor(20, 170);
  g.printf("x %4d  y %4d", kodeck.stick.x, kodeck.stick.y);

  // Buttons
  for (int i = 0; i < BUTTON_COUNT; i++) {
    int x = 150 + (i % 3) * 56, y = 40 + (i / 3) * 40;
    bool on = kodeck.held((KodeckButton)i);
    if (on) g.fillRoundRect(x, y, 50, 30, 6, ORANGE);
    else g.drawRoundRect(x, y, 50, 30, 6, GREY);
    g.setTextColor(on ? BLACK : WHITE);
    g.drawString(NAMES[i], x + 6, y + 11);
  }

  // Battery
  g.setTextColor(WHITE);
  g.setCursor(150, 130);
  g.printf("Battery %.2f V  %d%%", kodeck.battery.volts(), kodeck.battery.percent());
  g.setCursor(150, 146);
  g.print(kodeck.battery.usb() ? "USB power: yes" : "USB power: no");
  g.setCursor(150, 162);
  g.print(kodeck.touch.ok() ? "Touch: OK" : "Touch: no answer");
  g.setCursor(150, 178);
  g.print(kodeck.sound.ok() ? "Sound: OK (A, B, START)" : "Sound: did not start");
  g.setCursor(150, 194);
  g.printf("Brightness %d (SELECT)", LEVELS[level]);

  // Touch: circles under the fingers
  if (kodeck.touch.count >= 1) g.drawCircle(kodeck.touch.x, kodeck.touch.y, 16, CYAN);
  if (kodeck.touch.count >= 2) g.drawCircle(kodeck.touch.x2, kodeck.touch.y2, 16, YELLOW);
  g.setTextColor(GREY);
  g.setCursor(8, 222);
  g.printf("Touch: %d finger(s)  %3d,%3d", kodeck.touch.count, kodeck.touch.x, kodeck.touch.y);

  kodeck.show();
}
