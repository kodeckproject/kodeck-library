// Example 7. Touch screen: drawing with a finger
//
// Touch a colour at the top to choose it, then draw below.
//   B      clear the picture
//   L / R  thinner / thicker brush
//
// This example draws straight onto kodeck.screen and never clears it,
// so every line stays until you press B.

#include <Kodeck.h>

const uint16_t PALETTE[] = {WHITE, ORANGE, YELLOW, GREEN, CYAN, BLUE, PURPLE, PINK, RED, BLACK};
const int COLOURS = 10;
const int BAR = 28;  // height of the colour bar at the top

uint16_t color = ORANGE;
int brush = 4;
int lastX = -1, lastY = -1;  // where the finger was in the previous frame

void drawBar() {
  int w = 320 / COLOURS;
  for (int i = 0; i < COLOURS; i++) {
    kodeck.screen.fillRect(i * w, 0, w, BAR, PALETTE[i]);
    if (PALETTE[i] == color) kodeck.screen.drawRect(i * w + 2, 2, w - 4, BAR - 4, i == 0 ? BLACK : WHITE);
  }
  kodeck.screen.drawFastHLine(0, BAR, 320, DARKGREY);
}

void clearPicture() {
  kodeck.screen.fillScreen(BLACK);
  kodeck.sound.slide(400, 1200, 120);
}

void setup() {
  kodeck.begin();
  clearPicture();
  if (!kodeck.touch.ok()) {
    kodeck.screen.setTextColor(RED);
    kodeck.screen.drawString("No touch controller found", 60, 110);
  }
}

void loop() {
  if (kodeck.pressed(BUTTON_B)) clearPicture();
  if (kodeck.pressed(BUTTON_L) && brush > 1) brush--;
  if (kodeck.pressed(BUTTON_R) && brush < 16) brush++;

  if (kodeck.touch.touched()) {
    int x = kodeck.touch.x, y = kodeck.touch.y;
    if (y < BAR) {
      color = PALETTE[x * COLOURS / 320];  // which colour is under the finger
      lastX = -1;
    } else {
      if (lastX >= 0) {
        // a thick line from the previous point: no gaps when the finger moves fast
        kodeck.screen.drawWideLine(lastX, lastY, x, y, brush, color);
      }
      kodeck.screen.fillCircle(x, y, brush / 2, color);
      lastX = x;
      lastY = y;
    }
  } else {
    lastX = -1;  // finger lifted: the next line starts fresh
  }

  drawBar();
  kodeck.screen.fillRect(286, BAR + 4, 30, 30, BLACK);
  kodeck.screen.fillCircle(301, BAR + 19, brush / 2 + 1, color);  // brush preview
  kodeck.show();
}
