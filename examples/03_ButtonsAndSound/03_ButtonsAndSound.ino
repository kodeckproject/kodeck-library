// Example 3. Buttons and sound: shots and sound effects
//
//   A      shoot (a short "pew")
//   B      a bomb: noise, and all shots disappear
//   START  sound on / off
//
// kodeck.pressed(BUTTON_A) is true only in the frame where the button went down,
// kodeck.held(BUTTON_A) is true for as long as it is held.
// Try it: hold A for automatic fire, or change the numbers in kodeck.sound.slide(...).

#include <Kodeck.h>

float shipX = 150;

// Up to 20 shots at a time
const int MAX_SHOTS = 20;
float shotX[MAX_SHOTS], shotY[MAX_SHOTS];
bool shotAlive[MAX_SHOTS];

void fire() {
  for (int i = 0; i < MAX_SHOTS; i++) {
    if (!shotAlive[i]) {  // the first free place
      shotX[i] = shipX + 9;
      shotY[i] = 196;
      shotAlive[i] = true;
      kodeck.sound.slide(1600, 700, 60);  // from 1600 Hz down to 700 Hz in 60 ms
      return;
    }
  }
}

void setup() {
  kodeck.begin();
}

void loop() {
  shipX = constrain(shipX + kodeck.stick.x * 5 / 100.0, 0, 300);

  if (kodeck.pressed(BUTTON_A)) fire();
  if (kodeck.held(BUTTON_A) && kodeck.frame() % 6 == 0) fire();  // held: 5 shots per second

  if (kodeck.pressed(BUTTON_B)) {
    for (int i = 0; i < MAX_SHOTS; i++) shotAlive[i] = false;
    kodeck.sound.noise(300, 0.7);
  }

  if (kodeck.pressed(BUTTON_START)) {
    kodeck.sound.mute(!kodeck.sound.muted());
    if (!kodeck.sound.muted()) kodeck.sound.beep(880, 80);
  }

  kodeck.screen.fillScreen(BLACK);
  for (int i = 0; i < MAX_SHOTS; i++) {
    if (!shotAlive[i]) continue;
    shotY[i] = shotY[i] - 6;
    if (shotY[i] < 0) shotAlive[i] = false;
    kodeck.screen.fillRect(shotX[i], shotY[i], 2, 8, YELLOW);
  }
  kodeck.screen.fillTriangle(shipX, 220, shipX + 10, 196, shipX + 20, 220, ORANGE);

  kodeck.screen.setTextColor(GREY);
  kodeck.screen.setCursor(4, 4);
  kodeck.screen.print("A shoot   B bomb   START sound ");
  kodeck.screen.print(kodeck.sound.muted() ? "off" : "on");

  kodeck.show();
}
