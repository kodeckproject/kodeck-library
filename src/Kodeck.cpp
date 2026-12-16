// Kodeck library: screen, controls, touch, battery, saving.
#include "Kodeck.h"

#include <Preferences.h>
#include <Wire.h>

Kodeck kodeck;

// ======================= Display =======================
// The display is alone on SPI2, on that bus's own pins: the signal skips the GPIO matrix,
// so the bus can run at 40 or even 80 MHz.
KodeckDisplay::KodeckDisplay() {
  {
    auto cfg = _bus.config();
    cfg.spi_host = SPI2_HOST;
    cfg.spi_mode = 0;
    cfg.freq_write = kd::LCD_FREQ;
    cfg.freq_read = 16000000;
    cfg.spi_3wire = false;
    cfg.use_lock = true;
    cfg.dma_channel = SPI_DMA_CH_AUTO;
    cfg.pin_sclk = kd::PIN_LCD_SCK;
    cfg.pin_mosi = kd::PIN_LCD_MOSI;
    cfg.pin_miso = -1;
    cfg.pin_dc = kd::PIN_LCD_DC;
    _bus.config(cfg);
    _panel.setBus(&_bus);
  }
  {
    auto cfg = _panel.config();
    cfg.pin_cs = kd::PIN_LCD_CS;
    cfg.pin_rst = kd::PIN_LCD_RST;
    cfg.pin_busy = -1;
    cfg.memory_width = 240;
    cfg.memory_height = 320;
    cfg.panel_width = 240;
    cfg.panel_height = 320;
    cfg.offset_x = 0;
    cfg.offset_y = 0;
    cfg.offset_rotation = 0;
    cfg.dummy_read_pixel = 8;
    cfg.dummy_read_bits = 1;
    cfg.readable = false;
    cfg.invert = kd::LCD_INVERT;
    cfg.rgb_order = kd::LCD_BGR;
    cfg.dlen_16bit = false;
    cfg.bus_shared = false;
    _panel.config(cfg);
  }
  {
    auto cfg = _light.config();
    cfg.pin_bl = kd::PIN_LCD_BL;
    cfg.invert = false;
    cfg.freq = 20000;  // 20 kHz: no flicker and no whine
    cfg.pwm_channel = 7;
    _light.config(cfg);
    _panel.setLight(&_light);
  }
  setPanel(&_panel);
}

// ======================= Touch (FT6336U) =======================
// Registers: 0x02 number of fingers; 0x03-0x06 first finger, 0x09-0x0C second finger.
bool KodeckTouch::readRegs(uint8_t reg, uint8_t* buf, int n) {
  Wire.beginTransmission(kd::TOUCH_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)kd::TOUCH_ADDR, n) != n) return false;
  for (int i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}

bool KodeckTouch::begin(int width, int height) {
  _w = width;
  _h = height;
  Wire.begin(kd::PIN_TOUCH_SDA, kd::PIN_TOUCH_SCL, kd::TOUCH_I2C_FREQ);
  Wire.setTimeOut(5);
  Wire.beginTransmission(kd::TOUCH_ADDR);
  _ok = Wire.endTransmission() == 0;
  return _ok;
}

// The controller counts in portrait (240 x 320); the screen is used in landscape.
void KodeckTouch::map(int rx, int ry, int& sx, int& sy) const {
  int x = rx, y = ry;
  if (kd::TOUCH_SWAP_XY) {
    int t = x;
    x = y;
    y = t;
  }
  if (kd::TOUCH_INVERT_X) x = _w - 1 - x;
  if (kd::TOUCH_INVERT_Y) y = _h - 1 - y;
  sx = constrain(x, 0, _w - 1);
  sy = constrain(y, 0, _h - 1);
}

void KodeckTouch::update() {
  if (!_ok) return;
  uint8_t d[11];  // registers 0x02 ... 0x0C
  if (!readRegs(0x02, d, 11)) {
    count = 0;
    return;
  }
  int n = d[0] & 0x0F;
  if (n > 2) n = 0;  // noise right after switching on
  count = n;
  if (n >= 1) {
    int rx = ((d[1] & 0x0F) << 8) | d[2];
    int ry = ((d[3] & 0x0F) << 8) | d[4];
    map(rx, ry, x, y);
  }
  if (n >= 2) {
    int rx = ((d[7] & 0x0F) << 8) | d[8];
    int ry = ((d[9] & 0x0F) << 8) | d[10];
    map(rx, ry, x2, y2);
  }
}

// ======================= Battery =======================
float KodeckBattery::volts() const {
  // 100k/100k divider: the pin sees half of the battery voltage
  return analogReadMilliVolts(kd::PIN_BAT_ADC) * 2 / 1000.0f;
}

int KodeckBattery::percent() const {
  // Typical discharge curve of a single lithium cell under a light load
  static const float V[] = {3.30f, 3.50f, 3.60f, 3.70f, 3.75f, 3.80f, 3.85f, 3.90f, 4.00f, 4.10f, 4.20f};
  static const int P[] = {0, 5, 10, 20, 30, 42, 54, 65, 80, 92, 100};
  float v = volts();
  if (v <= V[0]) return 0;
  for (int i = 1; i < 11; i++) {
    if (v < V[i]) return P[i - 1] + (int)((v - V[i - 1]) / (V[i] - V[i - 1]) * (P[i] - P[i - 1]));
  }
  return 100;
}

bool KodeckBattery::usb() const {
  return analogReadMilliVolts(kd::PIN_USB_DET) > 1500;  // USB connected: about 2.5 V, without USB: 0 V
}

// ======================= Stick =======================
namespace {
struct Axis {
  int pin;
  bool invert;
  float center = 2048;
  int minv = 1748, maxv = 2348;
  float filt = 2048;
};
Axis axX{kd::STICK_SWAP_XY ? kd::PIN_STICK_Y : kd::PIN_STICK_X, kd::STICK_INVERT_X};
Axis axY{kd::STICK_SWAP_XY ? kd::PIN_STICK_X : kd::PIN_STICK_Y, kd::STICK_INVERT_Y};

int readAvg(int pin, int n) {
  long sum = 0;
  for (int i = 0; i < n; i++) sum += analogRead(pin);
  return sum / n;
}

void calibrate(Axis& a) {
  int c = readAvg(a.pin, 64);
  a.center = c;
  a.filt = c;
  a.minv = c - 300;  // the edges widen by themselves when the stick is pushed all the way
  a.maxv = c + 300;
}

int readAxis(Axis& a) {
  a.filt += (readAvg(a.pin, 8) - a.filt) * 0.35f;
  return (int)lroundf(a.filt);
}

int percentOf(Axis& a, int raw) {
  if (raw < a.minv) a.minv = raw;
  if (raw > a.maxv) a.maxv = raw;
  float d = raw - a.center;
  float span = (d >= 0) ? (a.maxv - a.center) : (a.center - a.minv);
  if (span < 1) span = 1;
  float v = constrain(d * 100.0f / span, -100.0f, 100.0f);
  return (int)lroundf(a.invert ? -v : v);
}

const int BUTTON_PINS[BUTTON_COUNT] = {kd::PIN_BTN_A, kd::PIN_BTN_B, kd::PIN_BTN_Y,
                                       kd::PIN_BTN_X, kd::PIN_BTN_L, kd::PIN_BTN_R};
Preferences prefs;
bool prefsOpen = false;
}  // namespace

void Kodeck::readStick() {
  int rx = readAxis(axX), ry = readAxis(axY);
  int px = percentOf(axX, rx), py = percentOf(axY, ry);
  float m = sqrtf((float)px * px + (float)py * py);
  if (m < kd::STICK_DEADZONE) {
    stick.x = stick.y = 0;
    // while the stick rests, follow its centre slowly: it drifts a little with temperature
    axX.center += (rx - axX.center) * 0.02f;
    axY.center += (ry - axY.center) * 0.02f;
    return;
  }
  float k = (m - kd::STICK_DEADZONE) / (100.0f - kd::STICK_DEADZONE) * 100.0f / m;
  stick.x = constrain((int)lroundf(px * k), -100, 100);
  stick.y = -constrain((int)lroundf(py * k), -100, 100);  // the axis counts upwards; the screen counts down
}

// ======================= Kodeck =======================
Kodeck::Kodeck() : screen(&lcd) {}

bool Kodeck::begin() {
  if (_begun) return true;
  Serial.begin(115200);

  pinMode(kd::PIN_SD_CS, OUTPUT);
  digitalWrite(kd::PIN_SD_CS, HIGH);  // the memory card shares the display's wires: keep it quiet
  lcd.init();
  lcd.setRotation(kd::LCD_ROTATION);
  lcd.setBrightness(_brightness);
  lcd.fillScreen(BLACK);

  // The picture is drawn in memory and sent in one go: no flicker.
  screen.setColorDepth(16);
  screen.setPsram(psramFound());
  if (!screen.createSprite(lcd.width(), lcd.height())) {
    screen.setPsram(false);
    if (!screen.createSprite(lcd.width(), lcd.height())) {
      lcd.setTextColor(WHITE, BLACK);
      lcd.drawString("Kodeck: not enough memory for the picture.", 8, 8);
      lcd.drawString("Arduino IDE: Tools > PSRAM > OPI PSRAM", 8, 24);
      Serial.println("Kodeck: createSprite failed, enable OPI PSRAM");
    }
  }

  for (int pin : BUTTON_PINS) pinMode(pin, INPUT_PULLUP);
  pinMode(kd::PIN_AMP_SD, OUTPUT);
  digitalWrite(kd::PIN_AMP_SD, LOW);
  analogReadResolution(12);

  calibrate(axX);  // the stick must rest during these few milliseconds
  calibrate(axY);

  if (!touch.begin(lcd.width(), lcd.height())) Serial.println("Kodeck: no touch controller");
  if (!sound.begin()) Serial.println("Kodeck: sound did not start");

  _begun = true;
  update();
  _prev = _now;  // a button held during start does not count as pressed
  _lastFrame = millis();
  return true;
}

void Kodeck::update() {
  _prev = _now;
  uint8_t now = 0;
  for (int i = 0; i < BUTTON_COUNT; i++) {
    if (digitalRead(BUTTON_PINS[i]) == LOW) now |= 1u << i;
  }
  _now = now;
  readStick();
  touch.update();
  radio.update();
}

void Kodeck::show() {
  if (card.busy()) card.end();  // the display needs its wires back
  if (screen.getBuffer()) screen.pushSprite(0, 0);

  uint32_t now = millis();
  int32_t wait = (int32_t)(_lastFrame + _frameMs - now);
  if (wait > 0) {
    delay(wait);
    now = millis();
  }
  uint32_t dt = now - _lastFrame;
  _lastFrame = now;
  float f = 1000.0f / (dt ? dt : 1);
  _fps = _fps ? _fps * 0.9f + f * 0.1f : f;
  _frame++;
  update();
}

bool Kodeck::pressed(KodeckButton b) const {
  return b < BUTTON_COUNT && (_now & (1u << b)) && !(_prev & (1u << b));
}

bool Kodeck::held(KodeckButton b) const {
  return b < BUTTON_COUNT && (_now & (1u << b));
}

bool Kodeck::released(KodeckButton b) const {
  return b < BUTTON_COUNT && !(_now & (1u << b)) && (_prev & (1u << b));
}

void Kodeck::setFps(int fps) {
  fps = constrain(fps, 1, 60);
  _frameMs = 1000 / fps;
}

void Kodeck::brightness(uint8_t level) {
  _brightness = level;
  lcd.setBrightness(level);
}

void Kodeck::save(const char* key, int32_t value) {
  if (!prefsOpen) prefsOpen = prefs.begin("kodeck", false);
  if (prefsOpen) prefs.putInt(key, value);
}

int32_t Kodeck::load(const char* key, int32_t fallback) {
  if (!prefsOpen) prefsOpen = prefs.begin("kodeck", false);
  return prefsOpen ? prefs.getInt(key, fallback) : fallback;
}
