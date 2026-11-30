// Example 10. Pong for two: one ball, two screens
//
// Upload to two consoles. The two screens work like one long table: a ball that leaves
// the top of your screen enters the top of your friend's screen, flying towards their paddle.
// The orange bar at the top shows where your friend's paddle is.
// Miss the ball and your friend gets a point. First to 7 wins; START plays again.
//
// Only the console that has the ball on its screen moves it. When the ball leaves,
// it sends a BALL message with the position and speed, so the other console takes over.
// Every console also sends its STATE ten times per second: paddle, misses, "I have the ball".
// If a BALL message is lost and nobody has the ball for 2 seconds, a new ball is served.

#include <Kodeck.h>

enum MsgType : uint8_t { MSG_STATE = 1, MSG_BALL = 2 };

struct Msg {
  uint8_t type;
  uint8_t misses;   // STATE: how many times the sender missed
  uint8_t hasBall;  // STATE: 1 when the ball is on the sender's screen
  uint8_t roundNo;  // STATE: which game the sender plays
  uint8_t ballId;   // BALL: number of this pass, to ignore the second copy
  int16_t x;        // STATE: sender's paddle, seen from your side; BALL: where it enters your screen
  int16_t vx;       // BALL: speed across, in hundredths of a pixel per frame
  int16_t vy;       // BALL: speed down your screen, in hundredths
};

const int PADDLE_W = 56, PADDLE_Y = 222, R = 5;
const int WIN = 7;

float paddleX = 132;
int otherPaddleX = 132;
bool hasBall = false;
float bx, by, vx, vy;
int myMisses = 0, otherMisses = 0;
bool otherHasBall = false;
uint8_t roundNo = 0;
uint8_t nextBallId = 0;
int lastBallIn = -1;
uint32_t otherId = 0, lastHeard = 0, lastState = 0, lastBallSeen = 0, serveAt = 0;

bool gameOver() { return myMisses >= WIN || otherMisses >= WIN; }

void serve() {
  hasBall = true;
  bx = 160;
  by = 120;
  vx = random(-200, 201) / 100.0;
  vy = -3;  // first towards the friend
  kodeck.sound.beep(520, 80, 0.3);
}

void newGame() {
  myMisses = otherMisses = 0;
  hasBall = false;
  lastBallSeen = millis();
  serveAt = (kodeck.radio.id() < otherId) ? millis() + 1000 : 0;  // the smaller number serves
}

void sendState() {
  Msg m = {MSG_STATE, (uint8_t)myMisses, (uint8_t)hasBall, roundNo, 0, (int16_t)(320 - paddleX - PADDLE_W), 0, 0};
  kodeck.radio.send(m);
}

void passBall() {  // the ball left the top of our screen
  Msg m = {MSG_BALL, 0, 0, roundNo, nextBallId++, (int16_t)(320 - bx), (int16_t)(-vx * 100), (int16_t)(-vy * 100)};
  kodeck.radio.send(m);
  kodeck.radio.send(m);
  hasBall = false;
}

void readRadio() {
  Msg m;
  uint32_t from;
  while (kodeck.radio.receive(m, &from)) {
    if (otherId == 0) {
      otherId = from;
      newGame();
    }
    if (from != otherId) continue;
    lastHeard = millis();
    if (m.type == MSG_STATE) {
      otherPaddleX = m.x;
      otherMisses = m.misses;
      otherHasBall = m.hasBall;
      if ((int8_t)(m.roundNo - roundNo) > 0) {  // the friend started a new game
        roundNo = m.roundNo;
        newGame();
      }
    } else if (m.type == MSG_BALL && m.roundNo == roundNo && m.ballId != lastBallIn) {
      lastBallIn = m.ballId;
      hasBall = true;
      bx = m.x;
      by = -R;
      vx = m.vx / 100.0;
      vy = m.vy / 100.0;
    }
  }
}

void moveBall() {
  bx += vx;
  by += vy;
  if (bx < R) { bx = R; vx = fabs(vx); }
  if (bx > 320 - R) { bx = 320 - R; vx = -fabs(vx); }

  // the paddle: the further from its middle, the more the ball goes sideways
  if (vy > 0 && by + R >= PADDLE_Y && by + R <= PADDLE_Y + 10 && bx > paddleX - R && bx < paddleX + PADDLE_W + R) {
    vy = -min(fabs(vy) + 0.25, 9.0);
    vx = constrain(vx + (bx - (paddleX + PADDLE_W / 2)) / (PADDLE_W / 2) * 2, -6.0, 6.0);
    kodeck.sound.beep(880, 40, 0.3);
  }

  if (by < -R) passBall();
  if (by > 240 + R) {  // missed
    hasBall = false;
    myMisses++;
    kodeck.sound.slide(500, 120, 300, 0.6);
    if (!gameOver()) serveAt = millis() + 1000;
  }
}

void draw() {
  auto& g = kodeck.screen;
  g.fillScreen(BLACK);
  g.setTextDatum(middle_center);
  if (otherId == 0) {
    g.setTextColor(WHITE);
    g.drawString("Waiting for a second Kodeck...", 160, 110);
    g.setTextColor(GREY);
    g.drawString("Start Pong for two on another console", 160, 134);
    g.setTextDatum(top_left);
    return;
  }
  for (int y = 30; y < 210; y += 16) g.drawFastVLine(160, y, 8, DARKGREY);  // net
  g.fillRect(otherPaddleX, 4, PADDLE_W, 6, ORANGE);
  g.fillRoundRect(paddleX, PADDLE_Y, PADDLE_W, 8, 3, CYAN);
  if (hasBall) g.fillCircle(bx, by, R, WHITE);

  g.setTextColor(GREY);
  g.setTextSize(2);
  g.drawString(String(otherMisses) + " : " + String(myMisses), 160, 120);  // you : friend
  g.setTextSize(1);
  g.drawString("you         friend", 160, 140);
  if (gameOver()) {
    g.setTextSize(2);
    g.setTextColor(otherMisses >= WIN ? YELLOW : RED);
    g.drawString(otherMisses >= WIN ? "YOU WIN" : "YOU LOSE", 160, 80);
    g.setTextSize(1);
    g.setTextColor(WHITE);
    g.drawString("START: new game", 160, 170);
  }
  g.setTextDatum(top_left);
}

void setup() {
  kodeck.begin();
  kodeck.radio.begin("PONG2");
}

void loop() {
  readRadio();
  paddleX = constrain(paddleX + kodeck.stick.x * 7 / 100.0, 0, 320 - PADDLE_W);

  if (otherId != 0) {
    if (millis() - lastHeard > 3000) {  // the friend went quiet: wait for anyone again
      otherId = 0;
      hasBall = false;
    } else if (gameOver()) {
      if (kodeck.pressed(BUTTON_START)) {
        roundNo++;
        newGame();
      }
    } else {
      if (hasBall) moveBall();
      if (serveAt && millis() >= serveAt) {
        serveAt = 0;
        serve();
      }
      // nobody has had the ball for 2 s (a lost message): the smaller number serves
      if (hasBall || otherHasBall || serveAt) lastBallSeen = millis();
      else if (millis() - lastBallSeen > 2000 && kodeck.radio.id() < otherId) serve();
    }
  }

  if (millis() - lastState >= 100) {
    lastState = millis();
    sendState();
  }
  draw();
  kodeck.show();
}
