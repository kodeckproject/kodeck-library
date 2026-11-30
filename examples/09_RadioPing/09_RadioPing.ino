// Example 9. Radio ping: the smallest program for two (or more) consoles
//
// Upload it to two consoles. Press A on one of them: the other one beeps and flashes
// in the sender's colour. The screen shows how many consoles are nearby.
// Use it to check that the radio works, then build on it.
//
//   A  send a ping        L / R  change your colour
//
// kodeck.radio.begin("PING")   only consoles with the same name hear each other
// kodeck.radio.send(msg)       sends a struct to every one of them
// kodeck.radio.receive(msg)    takes the next message that has arrived

#include <Kodeck.h>

struct Ping {
  uint16_t color;   // the sender's colour
  uint16_t number;  // how many pings the sender has sent
};

const uint16_t COLOURS[] = {ORANGE, CYAN, YELLOW, GREEN, PINK, PURPLE};
int myColour = 0;
uint16_t sent = 0;
uint16_t flashColour = BLACK;
int flashFrames = 0;
uint16_t lastNumber = 0;
uint32_t lastFrom = 0;

void setup() {
  kodeck.begin();
  kodeck.radio.begin("PING");
  myColour = kodeck.radio.id() % 6;  // different consoles usually start with different colours
}

void loop() {
  if (kodeck.pressed(BUTTON_L)) myColour = (myColour + 5) % 6;
  if (kodeck.pressed(BUTTON_R)) myColour = (myColour + 1) % 6;

  if (kodeck.pressed(BUTTON_A)) {
    sent++;
    Ping p = {COLOURS[myColour], sent};
    kodeck.radio.send(p);
    kodeck.sound.beep(660, 60, 0.3);
  }

  Ping p;
  uint32_t from;
  while (kodeck.radio.receive(p, &from)) {
    flashColour = p.color;
    flashFrames = 10;
    lastNumber = p.number;
    lastFrom = from;
    kodeck.sound.slide(880, 1320, 120);
  }

  auto& g = kodeck.screen;
  g.fillScreen(flashFrames > 0 ? flashColour : BLACK);
  if (flashFrames > 0) flashFrames--;

  g.fillCircle(160, 100, 40, COLOURS[myColour]);  // my colour
  g.setTextDatum(middle_center);
  g.setTextColor(WHITE);
  g.drawString("A: ping   L / R: colour", 160, 160);
  g.setTextColor(GREY);
  g.drawString(String("Consoles nearby: ") + kodeck.radio.players(), 160, 184);
  g.drawString(String("This console: ") + String(kodeck.radio.id(), HEX), 160, 202);
  if (lastFrom) g.drawString(String("Last ping #") + lastNumber + " from " + String(lastFrom, HEX), 160, 220);
  g.setTextDatum(top_left);

  kodeck.show();
}
