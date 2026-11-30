// Example 6. High score: a record that survives switching off
//
// Dodge the falling blocks for as long as you can. The score is the number of seconds.
// The best score is saved with kodeck.save() and read back with kodeck.load(),
// so it is still there after the console is switched off.
//   START  play again      SELECT + START  erase the record
//
// The program is split into small functions: resetGame(), moveBlocks(), drawGame().
// Each one does one job, which makes the loop() short and easy to read.

#include <Kodeck.h>

const int BLOCKS = 6;
float blockX[BLOCKS], blockY[BLOCKS], blockSpeed[BLOCKS];
float playerX = 150;
const int PLAYER_Y = 210;
uint32_t startTime;
int seconds = 0;
int best = 0;
bool playing = true;
bool newRecord = false;

void placeBlock(int i) {
  blockX[i] = random(0, 290);
  blockY[i] = -random(20, 240);  // start above the screen, at different heights
  blockSpeed[i] = 2 + random(0, 20) / 10.0;
}

void resetGame() {
  for (int i = 0; i < BLOCKS; i++) placeBlock(i);
  playerX = 150;
  startTime = millis();
  seconds = 0;
  playing = true;
  newRecord = false;
}

// Moves every block; returns true if one of them hit the player
bool moveBlocks() {
  bool hit = false;
  float extra = seconds * 0.08;  // it gets harder with time
  for (int i = 0; i < BLOCKS; i++) {
    blockY[i] = blockY[i] + blockSpeed[i] + extra;
    if (blockY[i] > 240) placeBlock(i);
    if (blockX[i] < playerX + 20 && playerX < blockX[i] + 30 && blockY[i] + 20 > PLAYER_Y && blockY[i] < PLAYER_Y + 16) hit = true;
  }
  return hit;
}

void endGame() {
  playing = false;
  kodeck.sound.noise(400, 0.6);
  if (seconds > best) {
    best = seconds;
    newRecord = true;
    kodeck.save("best", best);  // written to flash memory
  }
}

void drawGame() {
  auto& g = kodeck.screen;
  g.fillScreen(BLACK);
  for (int i = 0; i < BLOCKS; i++) g.fillRect(blockX[i], blockY[i], 30, 20, RED);
  g.fillRoundRect(playerX, PLAYER_Y, 20, 16, 4, CYAN);

  g.setTextColor(WHITE);
  g.setCursor(4, 4);
  g.printf("TIME %d   BEST %d", seconds, best);
  if (!playing) {
    g.setTextDatum(middle_center);
    g.setTextSize(2);
    g.setTextColor(newRecord ? YELLOW : WHITE);
    g.drawString(newRecord ? "NEW RECORD!" : "HIT!", 160, 100);
    g.setTextSize(1);
    g.setTextColor(WHITE);
    g.drawString("START: play again", 160, 130);
    g.setTextDatum(top_left);
  }
}

void setup() {
  kodeck.begin();
  best = kodeck.load("best", 0);  // 0 if nothing has been saved yet
  resetGame();
}

void loop() {
  if (playing) {
    playerX = constrain(playerX + kodeck.stick.x * 6 / 100.0, 0, 300);
    seconds = (millis() - startTime) / 1000;
    if (moveBlocks()) endGame();
  } else if (kodeck.pressed(BUTTON_START)) {
    if (kodeck.held(BUTTON_SELECT)) {  // SELECT + START: erase the record
      best = 0;
      kodeck.save("best", 0);
      kodeck.sound.slide(1200, 200, 300);
    }
    resetGame();
  }
  drawGame();
  kodeck.show();
}
