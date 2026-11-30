// Example 4. Collisions and score: catch the falling stars
//
// Move the basket with the stick and catch the stars. Every star is a point;
// three missed stars and the game is over. START plays again.
//
// The important part is touching(): two rectangles overlap when each one starts
// before the other one ends, both across and down.
// Try it: make the stars fall faster with every 5 points, or add a star that must be avoided.

#include <Kodeck.h>

float basketX = 140;
const int BASKET_Y = 214, BASKET_W = 44, BASKET_H = 12;

float starX, starY, starSpeed;
int score = 0;
int missed = 0;
bool gameOver = false;

// true when rectangle a and rectangle b overlap
bool touching(float ax, float ay, float aw, float ah, float bx, float by, float bw, float bh) {
  return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah;
}

void newStar() {
  starX = random(10, 300);
  starY = -10;
  starSpeed = 2 + score * 0.1;  // a little faster after every catch
}

void restart() {
  score = 0;
  missed = 0;
  gameOver = false;
  newStar();
}

void setup() {
  kodeck.begin();
  restart();
}

void loop() {
  if (!gameOver) {
    basketX = constrain(basketX + kodeck.stick.x * 6 / 100.0, 0, 320 - BASKET_W);
    starY = starY + starSpeed;

    if (touching(starX, starY, 10, 10, basketX, BASKET_Y, BASKET_W, BASKET_H)) {
      score = score + 1;
      kodeck.sound.slide(900, 1800, 80);
      newStar();
    } else if (starY > 240) {
      missed = missed + 1;
      kodeck.sound.slide(400, 150, 200);
      if (missed >= 3) gameOver = true;
      newStar();
    }
  } else if (kodeck.pressed(BUTTON_START)) {
    restart();
  }

  auto& g = kodeck.screen;
  g.fillScreen(BLACK);
  g.fillRect(starX, starY, 10, 10, YELLOW);
  g.fillRoundRect(basketX, BASKET_Y, BASKET_W, BASKET_H, 4, CYAN);

  g.setTextColor(WHITE);
  g.setTextSize(2);
  g.setCursor(8, 8);
  g.printf("%d", score);
  g.setTextSize(1);
  for (int i = 0; i < 3; i++) {  // three marks for the misses that are left
    if (i < 3 - missed) g.fillCircle(300 - i * 14, 14, 4, ORANGE);
    else g.drawCircle(300 - i * 14, 14, 4, DARKGREY);
  }

  if (gameOver) {
    g.setTextDatum(middle_center);
    g.setTextSize(2);
    g.drawString("GAME OVER", 160, 100);
    g.setTextSize(1);
    g.drawString("START: play again", 160, 130);
    g.setTextDatum(top_left);
  }
  kodeck.show();
}
