// Example 2. Moving with the stick: a ship that follows the analog stick
//
// kodeck.stick.x goes from -100 (left) to 100 (right),
// kodeck.stick.y from -100 (up) to 100 (down). Pushed a little: small number, slow ship.
//
// Try it: change `maxSpeed`, or make the ship wrap around the edges instead of stopping.

#include <Kodeck.h>

float shipX = 150, shipY = 180;  // where the ship is
float maxSpeed = 5;              // pixels per frame with the stick pushed all the way

// Stars in the background: 40 points, each with its own speed
const int STARS = 40;
float starX[STARS], starY[STARS], starSpeed[STARS];

void setup() {
  kodeck.begin();
  for (int i = 0; i < STARS; i++) {
    starX[i] = random(320);
    starY[i] = random(240);
    starSpeed[i] = random(5, 30) / 10.0;  // 0.5 ... 3 pixels per frame
  }
}

void loop() {
  // 1. Move the ship
  shipX = shipX + kodeck.stick.x * maxSpeed / 100;
  shipY = shipY + kodeck.stick.y * maxSpeed / 100;
  shipX = constrain(shipX, 0, 300);  // keep it on the screen
  shipY = constrain(shipY, 24, 220);

  // 2. Move the stars down; a star that leaves the screen starts again at the top
  for (int i = 0; i < STARS; i++) {
    starY[i] = starY[i] + starSpeed[i];
    if (starY[i] > 240) {
      starY[i] = 0;
      starX[i] = random(320);
    }
  }

  // 3. Draw everything
  kodeck.screen.fillScreen(BLACK);
  for (int i = 0; i < STARS; i++) {
    uint16_t c = starSpeed[i] > 2 ? WHITE : GREY;  // fast stars look closer and brighter
    kodeck.screen.drawPixel(starX[i], starY[i], c);
  }
  kodeck.screen.fillTriangle(shipX, shipY + 24, shipX + 10, shipY, shipX + 20, shipY + 24, CYAN);
  kodeck.screen.fillRect(shipX + 8, shipY + 24, 4, 4, ORANGE);  // engine flame

  kodeck.screen.setTextColor(GREY);
  kodeck.screen.setCursor(4, 4);
  kodeck.screen.printf("stick x %4d  y %4d", kodeck.stick.x, kodeck.stick.y);

  kodeck.show();
}
