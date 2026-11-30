// Example 1. First pixel: shapes and colours on the screen
//
// A small ship flies left and right along the bottom of the screen.
// Try it: change `speed` and `color`, press Upload, and watch the console.
// Colours to try: ORANGE, CYAN, YELLOW, WHITE, RED, GREEN, PINK, PURPLE.
//
// The screen is 320 pixels wide and 240 pixels high.
// x counts from the left edge, y counts from the top edge.

#include <Kodeck.h>

int speed = 3;
uint16_t color = ORANGE;
int x = 150, dir = 1;

void setup() {
  kodeck.begin();
}

void loop() {
  x = x + speed * dir;
  if (x < 0 || x > 300) dir = -dir;  // at an edge: turn around
  kodeck.screen.fillScreen(BLACK);
  kodeck.screen.fillTriangle(x, 220, x + 10, 196,
                             x + 20, 220, color);
  kodeck.show();
}
