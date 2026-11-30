// Example 5. Many objects: a wave of enemies
//
// 24 enemies move together, left and right, and step down at every edge.
// Shoot them all with A; the next wave is faster. If they reach your ship, START begins again.
//
// The enemies live in arrays: enemyX[i], enemyY[i], enemyAlive[i] for i from 0 to 23.
// One for-loop moves them all, another one draws them all.
// Try it: change ROWS and COLS, or let random enemies drop bombs with random().

#include <Kodeck.h>

const int ROWS = 3, COLS = 8;
const int ENEMIES = ROWS * COLS;
float enemyX[ENEMIES], enemyY[ENEMIES];
bool enemyAlive[ENEMIES];
float waveSpeed = 1;
int dir = 1;
int wave = 1;

float shipX = 150;
float shotX, shotY;
bool shotFlying = false;
int score = 0;
bool lost = false;

void newWave() {
  for (int i = 0; i < ENEMIES; i++) {
    enemyX[i] = 30 + (i % COLS) * 32;
    enemyY[i] = 30 + (i / COLS) * 24;
    enemyAlive[i] = true;
  }
  dir = 1;
}

void setup() {
  kodeck.begin();
  newWave();
}

void loop() {
  if (lost) {
    if (kodeck.pressed(BUTTON_START)) {
      lost = false;
      score = 0;
      wave = 1;
      waveSpeed = 1;
      newWave();
    }
  } else {
    shipX = constrain(shipX + kodeck.stick.x * 5 / 100.0, 0, 300);
    if (kodeck.pressed(BUTTON_A) && !shotFlying) {
      shotFlying = true;
      shotX = shipX + 9;
      shotY = 200;
      kodeck.sound.slide(1600, 700, 60, 0.3);
    }
    if (shotFlying) {
      shotY = shotY - 8;
      if (shotY < 0) shotFlying = false;
    }

    // 1. Is any enemy at an edge? Then all of them turn and step down.
    bool edge = false;
    for (int i = 0; i < ENEMIES; i++) {
      if (!enemyAlive[i]) continue;
      if ((dir > 0 && enemyX[i] > 300) || (dir < 0 && enemyX[i] < 4)) edge = true;
    }
    if (edge) dir = -dir;

    // 2. Move every enemy, check the shot and the ship
    int alive = 0;
    for (int i = 0; i < ENEMIES; i++) {
      if (!enemyAlive[i]) continue;
      enemyX[i] = enemyX[i] + waveSpeed * dir;
      if (edge) enemyY[i] = enemyY[i] + 8;
      if (shotFlying && shotX > enemyX[i] - 2 && shotX < enemyX[i] + 18 && shotY < enemyY[i] + 12 && shotY > enemyY[i]) {
        enemyAlive[i] = false;
        shotFlying = false;
        score = score + 10;
        kodeck.sound.noise(120, 0.4);
        continue;
      }
      if (enemyY[i] > 186) lost = true;
      alive = alive + 1;
    }

    if (alive == 0) {  // wave cleared
      wave = wave + 1;
      waveSpeed = waveSpeed + 0.5;
      kodeck.sound.slide(500, 1500, 300);
      newWave();
    }
  }

  auto& g = kodeck.screen;
  g.fillScreen(BLACK);
  for (int i = 0; i < ENEMIES; i++) {
    if (!enemyAlive[i]) continue;
    uint16_t c = (i / COLS == 0) ? PINK : (i / COLS == 1) ? PURPLE : CYAN;  // a colour per row
    g.fillRoundRect(enemyX[i], enemyY[i], 16, 12, 3, c);
    g.fillRect(enemyX[i] + 3, enemyY[i] + 4, 3, 3, BLACK);  // eyes
    g.fillRect(enemyX[i] + 10, enemyY[i] + 4, 3, 3, BLACK);
  }
  if (shotFlying) g.fillRect(shotX, shotY, 2, 8, YELLOW);
  g.fillTriangle(shipX, 220, shipX + 10, 196, shipX + 20, 220, ORANGE);

  g.setTextColor(WHITE);
  g.setCursor(4, 4);
  g.printf("SCORE %d   WAVE %d", score, wave);
  if (lost) {
    g.setTextDatum(middle_center);
    g.setTextSize(2);
    g.drawString("THEY LANDED", 160, 110);
    g.setTextSize(1);
    g.drawString("START: try again", 160, 140);
    g.setTextDatum(top_left);
  }
  kodeck.show();
}
