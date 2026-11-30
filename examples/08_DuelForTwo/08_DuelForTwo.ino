// Example 8. Game for two: a duel between two consoles
//
// Upload this program to two Kodeck consoles and switch both on. They find each other
// by radio in a few seconds, without a router and without the internet.
//
// Your ship is at the bottom of your screen. A shot that flies off the top of your screen
// appears at the top of your friend's screen and keeps flying down towards their ship.
// The orange mark at the top shows where your friend's ship is. Five hits and the round is over.
//
//   stick  move          A  shoot          START  new round (after the end)
//
// What the consoles tell each other (the Msg struct below):
//   STATE  ten times per second: "my ship is here, I have this many lives"
//   SHOT   when a shot leaves the screen: "a shot is coming to you at this x"
// Radio messages can get lost, so the STATE keeps coming, and every SHOT is sent twice.

#include <Kodeck.h>

enum MsgType : uint8_t { MSG_STATE = 1, MSG_SHOT = 2 };

struct Msg {
  uint8_t type;
  uint8_t lives;   // STATE: lives of the sender
  uint8_t roundNo; // STATE: which round the sender plays
  uint8_t shotId;  // SHOT: number of the shot, so that the second copy is ignored
  int16_t x;       // STATE: sender's ship, seen from your side; SHOT: where it enters your screen
};

struct Shot {
  float x, y;
  bool mine;   // true: flies up, away from me; false: comes down at me
  bool alive;
};

const int MAX_LIVES = 5;
const int SHIP_Y = 214;
const int MAX_SHOTS = 24;

enum GameState { WAITING, PLAYING, OVER };
GameState state = WAITING;

Shot shots[MAX_SHOTS];
float shipX = 150;
int lives = MAX_LIVES;
int otherLives = MAX_LIVES;
int otherX = 150;             // friend's ship, mirrored to our side
uint32_t otherId = 0;         // the console we play with
uint32_t lastHeard = 0;       // when it last sent something
uint32_t lastState = 0;       // when we last sent our STATE
uint32_t lastShot = 0;
uint8_t roundNo = 0;
uint8_t nextShotId = 0;
int lastShotIn = -1;          // last shot number received
bool iWon = false;
int flash = 0;                // frames of red flash after a hit

void newRound() {
  lives = MAX_LIVES;
  otherLives = MAX_LIVES;
  shipX = 150;
  for (int i = 0; i < MAX_SHOTS; i++) shots[i].alive = false;
  state = PLAYING;
  kodeck.sound.slide(400, 1200, 200);
}

void addShot(float x, float y, bool mine) {
  for (int i = 0; i < MAX_SHOTS; i++) {
    if (!shots[i].alive) {
      shots[i] = {x, y, mine, true};
      return;
    }
  }
}

void sendState() {
  Msg m = {MSG_STATE, (uint8_t)lives, roundNo, 0, (int16_t)(300 - shipX)};  // mirrored for the friend
  kodeck.radio.send(m);
}

void sendShot(float x) {
  Msg m = {MSG_SHOT, 0, roundNo, nextShotId++, (int16_t)(317 - x)};
  kodeck.radio.send(m);
  kodeck.radio.send(m);  // second copy, in case the first is lost
}

void readRadio() {
  Msg m;
  uint32_t from;
  while (kodeck.radio.receive(m, &from)) {
    if (otherId == 0) otherId = from;  // the first console we hear becomes our friend
    if (from != otherId) continue;     // other pairs playing nearby
    lastHeard = millis();

    if (m.type == MSG_STATE) {
      otherX = m.x;
      otherLives = m.lives;
      if ((int8_t)(m.roundNo - roundNo) > 0) {  // the friend started a new round
        roundNo = m.roundNo;
        newRound();
      }
      if (state == WAITING) newRound();
      if (state == PLAYING && m.roundNo == roundNo && otherLives == 0) {
        state = OVER;
        iWon = true;
        kodeck.sound.slide(600, 1800, 400);
      }
    } else if (m.type == MSG_SHOT && state == PLAYING && m.shotId != lastShotIn) {
      lastShotIn = m.shotId;
      addShot(m.x, -8, false);
    }
  }
}

void play() {
  shipX = constrain(shipX + kodeck.stick.x * 5 / 100.0, 0, 300);

  if (kodeck.held(BUTTON_A) && millis() - lastShot > 250) {
    lastShot = millis();
    addShot(shipX + 9, SHIP_Y - 10, true);
    kodeck.sound.slide(1600, 700, 60, 0.3);
  }

  for (int i = 0; i < MAX_SHOTS; i++) {
    Shot& s = shots[i];
    if (!s.alive) continue;
    if (s.mine) {
      s.y -= 7;
      if (s.y < -8) {  // gone over the top: now it is the friend's problem
        s.alive = false;
        sendShot(s.x);
      }
    } else {
      s.y += 5;
      if (s.y > SHIP_Y - 4 && s.y < SHIP_Y + 24 && s.x > shipX - 2 && s.x < shipX + 22) {
        s.alive = false;
        lives--;
        flash = 6;
        kodeck.sound.noise(250, 0.7);
        if (lives <= 0) {
          lives = 0;
          state = OVER;
          iWon = false;
          sendState();  // tell the friend right away
        }
      } else if (s.y > 240) {
        s.alive = false;
      }
    }
  }
}

void drawLives(int x, int y, int n, uint16_t color) {
  for (int i = 0; i < MAX_LIVES; i++) {
    if (i < n) kodeck.screen.fillRect(x + i * 10, y, 7, 7, color);
    else kodeck.screen.drawRect(x + i * 10, y, 7, 7, DARKGREY);
  }
}

void draw() {
  auto& g = kodeck.screen;
  g.fillScreen(flash > 0 ? 0x3000 : BLACK);
  if (flash > 0) flash--;
  g.setTextColor(WHITE);

  if (state == WAITING) {
    g.setTextDatum(middle_center);
    g.drawString("Waiting for a second Kodeck...", 160, 100);
    g.setTextColor(GREY);
    g.drawString("Start this game on another console nearby", 160, 124);
    g.drawString(String("This console: ") + String(kodeck.radio.id(), HEX), 160, 148);
    g.setTextDatum(top_left);
    return;
  }

  // the friend's ship: a mark at the top edge
  g.fillTriangle(otherX, 4, otherX + 20, 4, otherX + 10, 14, ORANGE);

  for (int i = 0; i < MAX_SHOTS; i++) {
    if (!shots[i].alive) continue;
    g.fillRect(shots[i].x, shots[i].y, 3, 8, shots[i].mine ? YELLOW : ORANGE);
  }

  g.fillTriangle(shipX, SHIP_Y + 24, shipX + 10, SHIP_Y, shipX + 20, SHIP_Y + 24, CYAN);

  g.setTextColor(GREY);
  g.drawString("FRIEND", 4, 20);
  drawLives(52, 20, otherLives, ORANGE);
  g.drawString("YOU", 230, 20);
  drawLives(258, 20, lives, CYAN);

  if (state == OVER) {
    g.setTextDatum(middle_center);
    g.setTextSize(3);
    g.setTextColor(iWon ? YELLOW : RED);
    g.drawString(iWon ? "YOU WIN" : "YOU LOSE", 160, 110);
    g.setTextSize(1);
    g.setTextColor(WHITE);
    g.drawString("START: new round", 160, 145);
    g.setTextDatum(top_left);
  }
}

void setup() {
  kodeck.begin();
  kodeck.radio.begin("DUEL");
}

void loop() {
  readRadio();

  if (state != WAITING && millis() - lastHeard > 3000) {  // the friend went quiet
    state = WAITING;
    otherId = 0;
    kodeck.sound.slide(800, 200, 300);
  }

  if (state == PLAYING) play();
  if (state == OVER && kodeck.pressed(BUTTON_START)) {
    roundNo++;
    newRound();
  }

  if (millis() - lastState >= 100) {  // ten times per second, also while waiting
    lastState = millis();
    sendState();
  }

  draw();
  kodeck.show();
}
