// ConsoleTest.ino — проверка экрана, стика и карты microSD на консоли Kodeck, плата v0.5
//
// Плата:      Kodeck v0.5 (ESP32-S3-WROOM-1 N16R8), в Arduino IDE — «ESP32S3 Dev Module»
//             Макет на DevKitC: A 17, B 18, Y 47, X 0, LCD_ROTATION 1, STICK_INVERT_X/Y false,
//             TOUCH_INVERT_X true, TOUCH_INVERT_Y false.
// Ядро:       esp32 by Espressif Systems 3.x
// Библиотека: LovyanGFX (Менеджер библиотек → «LovyanGFX» by lovyan03)
// Экран:      Hosyond 3,2″ IPS 320×240, ILI9341V, SPI
//
// Что делает:
//   1. Показывает по очереди RED, GREEN, BLUE, WHITE, BLACK — проверка цветов.
//   2. Меряет скорость экрана: сколько раз в секунду успевает залить весь экран.
//   3. Проверяет карту: тип, объём, скорость записи и чтения, пишет /console_test.txt.
//   4. Калибрует центр стика и рисует его положение. Кнопка X (держать 1 с) — заново найти центр.
//   5. Звук через MAX98357A: при старте короткая мелодия, дальше стик играет тон —
//      высота по оси Y (±1 октава от 440 Гц), громкость — насколько стик отклонён.
//   6. Кнопки: на экране ряд квадратиков L A B Y R X загорается при нажатии,
//      каждая кнопка пищит своей нотой. X держать 1 с — заново найти центр стика.
//   7. Яркость подсветки (ШИМ на IO21): R (IO16) — следующий уровень 100 → 70 → 40 → 15 %,
//      L (IO42) — предыдущий. Текущая яркость — в заголовке экрана («BL 100%»).
//   8. Тач FT6336U (I2C, адрес 0x38): справа в заголовке — найден ли он и координаты пальца,
//      под пальцем рисуется точка (второй палец — другим цветом). Через 1,5 с после того,
//      как палец убран, экран перерисовывается. Точка не под пальцем — см. TOUCH_SWAP_XY,
//      TOUCH_INVERT_X, TOUCH_INVERT_Y ниже. Подключение: CTP_SDA → переходник → IO3,
//      CTP_SCL → переходник → IO8, CTP_RST → 1 кОм → 3V3, CTP_INT не нужен.
//   9. Питание: под стиком строка «BAT 3.91V ~66% USB» — напряжение аккумулятора (делитель
//      100k/100k на IO1) и есть ли USB в TP4056 (делитель 100k/100k на IO2). Обновляется
//      два раза в секунду, в монитор порта — раз в 2 с.
//   Всё дублируется в мониторе порта на 115200.

#include <SPI.h>
#include <SD.h>
#include <Wire.h>
#include <ESP_I2S.h>
#include <LovyanGFX.hpp>

// ---------- Выводы ----------
// Экран (провода общие с картой)
constexpr int PIN_LCD_SCK  = 12;
constexpr int PIN_LCD_MOSI = 11;
constexpr int PIN_LCD_MISO = 41;   // SDO (MISO) экрана, через него читается карта
constexpr int PIN_LCD_CS   = 10;
constexpr int PIN_LCD_DC   = 13;   // на плате экрана подписан LCD_RS
constexpr int PIN_LCD_RST  = 14;
constexpr int PIN_LCD_BL   = 21;   // LED, подсветка
// Карта microSD
constexpr int PIN_SD_CS    = 39;
// Стик
constexpr int PIN_STICK_X  = 4;
constexpr int PIN_STICK_Y  = 5;
// Звук, модуль MAX98357A
constexpr int PIN_I2S_BCLK = 9;    // BCLK
constexpr int PIN_I2S_LRC  = 6;    // LRC (LRCLK, WS)
constexpr int PIN_I2S_DIN  = 7;    // DIN
constexpr int PIN_AMP_SD   = 15;   // SD усилителя: HIGH — включён, LOW — выключен
// Кнопки: одна ножка — на вывод, другая (по диагонали) — на GND, подтяжка внутренняя
// Ромб, как на геймпаде Xbox: Y сверху, B справа, A снизу, X слева
constexpr int PIN_BTN_A     = 18;
constexpr int PIN_BTN_B     = 17;
constexpr int PIN_BTN_Y     = 0;    // она же BOOT
constexpr int PIN_BTN_X     = 47;
// Боковые
constexpr int PIN_BTN_L     = 42;
constexpr int PIN_BTN_R     = 16;
// Тач экрана FT6336U, I2C — через переходник уровней (на гребёнке экрана 4,5 В!)
constexpr int PIN_TP_SDA   = 3;
constexpr int PIN_TP_SCL   = 8;
// Питание: середины делителей 100k/100k с платы питания (разъём: E — IO1, C — IO2)
constexpr int PIN_VBAT     = 1;   // напряжение аккумулятора / 2
constexpr int PIN_USB_DET  = 2;   // VBUS TP4056 / 2

// ---------- Что может понадобиться поменять ----------
constexpr bool     LCD_INVERT   = true;      // цвета в негативе — поставить false
constexpr bool     LCD_BGR      = false;     // RED показывается синим — поставить true
constexpr uint8_t  LCD_ROTATION = 3;         // картинка вверх ногами — поставить 1
constexpr uint32_t LCD_FREQ     = 40000000;  // потом попробовать 80000000
constexpr uint32_t SD_FREQ      = 20000000;  // карта не находится — 10000000 или 4000000
constexpr bool     SD_WRITE_TEST = true;     // false — ничего не писать на карту, только читать
constexpr bool     STICK_SWAP_XY  = false;   // оси перепутаны — true
constexpr bool     STICK_INVERT_X = true;    // точка едет не в ту сторону по X — false
constexpr bool     STICK_INVERT_Y = true;    // то же по Y
constexpr int      DEADZONE       = 15;      // мёртвая зона в центре, % хода
constexpr uint32_t AUDIO_RATE     = 22050;   // частота дискретизации, Гц
constexpr float    AUDIO_VOLUME   = 0.8f;    // громкость 0…1 (1 — максимум); хрипит — уменьшить
constexpr bool     AUDIO_SQUARE   = false;   // true — квадратная волна: громче, лучше для пьезо
constexpr uint32_t BL_PWM_FREQ    = 20000;   // ШИМ подсветки, Гц: выше слышимого, без мерцания
constexpr uint8_t  TOUCH_ADDR     = 0x38;    // адрес FT6336U на шине I2C
constexpr uint32_t TOUCH_I2C_FREQ = 100000;  // 100 кГц — надёжно через переходник уровней
// Тач отдаёт координаты «стоя» (240 × 320), экран повёрнут «лёжа» — оси надо переставить.
constexpr bool     TOUCH_SWAP_XY  = true;    // точка ходит поперёк пальца — поменять
constexpr bool     TOUCH_INVERT_X = false;   // точка зеркально по горизонтали — поменять
constexpr bool     TOUCH_INVERT_Y = true;    // точка зеркально по вертикали — поменять
// Экран и карта на одних проводах, но на разных контроллерах SPI:
// карта — SPI2 (объект SPI в Arduino), экран — SPI3. Если на одном контроллере,
// библиотека SD и LovyanGFX мешают друг другу и карта не находится.
constexpr spi_host_device_t LCD_SPI_HOST = SPI3_HOST;

// ---------- Экран ----------
// Экран — IPS-модуль с ILI9341V. Стандартные значения LovyanGFX ему не подходят: появляются
// засветы и след прошлой картинки. Здесь значения производителя модуля: lcdwiki.com,
// MSP3222/MSP3223, ILI9341V_Init.txt (как в библиотеке Kodeck, проверено на плате v0.5).
struct KodeckPanel : public lgfx::Panel_ILI9341 {
 protected:
  const uint8_t *getInitCommands(uint8_t listno) const override {
    static constexpr uint8_t list[] = {
        // команда, число байт, байты
        0xCF, 3, 0x00, 0xC1, 0x30,
        0xED, 4, 0x64, 0x03, 0x12, 0x81,
        0xE8, 3, 0x85, 0x00, 0x78,
        0xCB, 5, 0x39, 0x2C, 0x00, 0x34, 0x02,
        0xF7, 1, 0x20,
        0xEA, 2, 0x00, 0x00,
        0xC0, 1, 0x13,              // питание
        0xC1, 1, 0x13,
        0xC5, 2, 0x1C, 0x35,        // VCOM
        0xC7, 1, 0xC8,
        0xB1, 2, 0x00, 0x1B,        // 70 Гц
        0xF2, 1, 0x00,
        0x26, 1, 0x01,              // гамма
        0xE0, 15, 0x0F, 0x35, 0x31, 0x0B, 0x0E, 0x06, 0x49, 0xA7, 0x33, 0x07, 0x0F, 0x03, 0x0C, 0x0A, 0x00,
        0xE1, 15, 0x00, 0x0A, 0x0F, 0x04, 0x11, 0x08, 0x36, 0x58, 0x4D, 0x07, 0x10, 0x0C, 0x32, 0x34, 0x0F,
        0xB6, 3, 0x08, 0xC2, 0x27,  // развёртка как в LovyanGFX: от неё зависит LCD_ROTATION
        0x11, 0 + CMD_INIT_DELAY, 120,  // выход из сна
        0x38, 0,                        // обычный режим
        0x29, 0 + CMD_INIT_DELAY, 100,  // включить экран
        0xFF, 0xFF,                     // конец
    };
    return listno == 0 ? list : nullptr;
  }
};

class LGFX : public lgfx::LGFX_Device {
  KodeckPanel _panel;
  lgfx::Bus_SPI _bus;

 public:
  LGFX() {
    {
      auto cfg = _bus.config();
      cfg.spi_host    = LCD_SPI_HOST;
      cfg.spi_mode    = 0;
      cfg.freq_write  = LCD_FREQ;
      cfg.freq_read   = 16000000;
      cfg.spi_3wire   = false;
      cfg.use_lock    = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk    = PIN_LCD_SCK;
      cfg.pin_mosi    = PIN_LCD_MOSI;
      cfg.pin_miso    = PIN_LCD_MISO;
      cfg.pin_dc      = PIN_LCD_DC;
      _bus.config(cfg);
      _panel.setBus(&_bus);
    }
    {
      auto cfg = _panel.config();
      cfg.pin_cs           = PIN_LCD_CS;
      cfg.pin_rst          = PIN_LCD_RST;
      cfg.pin_busy         = -1;
      cfg.memory_width     = 240;
      cfg.memory_height    = 320;
      cfg.panel_width      = 240;
      cfg.panel_height     = 320;
      cfg.offset_x         = 0;
      cfg.offset_y         = 0;
      cfg.offset_rotation  = 0;
      cfg.dummy_read_pixel = 8;
      cfg.dummy_read_bits  = 1;
      cfg.readable         = true;
      cfg.invert           = LCD_INVERT;
      cfg.rgb_order        = LCD_BGR;
      cfg.dlen_16bit       = false;
      cfg.bus_shared       = true;   // на этой же шине карта
      _panel.config(cfg);
    }
    setPanel(&_panel);
  }
};

LGFX lcd;
LGFX_Sprite stickSpr(&lcd);
constexpr int BOX = 130;  // окно стика, пикселей

// Точка касания. Стоит до первой функции: Arduino IDE вставляет объявления функций
// перед первой из них, и тип в их параметрах должен быть уже известен.
struct TouchPoint {
  int rx, ry;     // как отдаёт тач
  int x, y;       // на экране
  uint8_t id;     // номер пальца
  uint8_t event;  // 0 — нажал, 1 — отпустил, 2 — держит
};

// ---------- Стик ----------
// Стик PSP после отпускания возвращается не точно в центр (по логу — на ~100 единиц АЦП
// в сторону), и показания шумят на ±10–20. Поэтому:
//   - каждое чтение — среднее из 16 замеров плюс сглаживание;
//   - мёртвая зона круглая, 15 % хода;
//   - пока стик в мёртвой зоне, центр медленно подтягивается к тому месту, где стик стоит.
constexpr int   STICK_SAMPLES = 16;     // замеров на одно чтение
constexpr float STICK_SMOOTH  = 0.35f;  // сглаживание: меньше — плавнее, но с задержкой
constexpr float CENTER_TRACK  = 0.02f;  // скорость подстройки центра

struct Axis {
  int pin;
  bool invert;
  float center = 2048;
  int minv = 0;
  int maxv = 4095;
  float filt = 2048;  // сглаженное значение
};

Axis axX{STICK_SWAP_XY ? PIN_STICK_Y : PIN_STICK_X, STICK_INVERT_X};
Axis axY{STICK_SWAP_XY ? PIN_STICK_X : PIN_STICK_Y, STICK_INVERT_Y};

int readAvg(int pin, int n) {
  long sum = 0;
  for (int i = 0; i < n; i++) sum += analogRead(pin);
  return sum / n;
}

// resetRange = true — заново искать края (при старте); false — только центр (кнопка X)
void calibrateCenter(Axis &a, bool resetRange) {
  int c = readAvg(a.pin, 64);
  a.center = c;
  a.filt = c;
  if (resetRange) {
    // Края сначала близко к центру, дальше раздвигаются сами,
    // пока стик водят по кругу до упора.
    a.minv = c - 300;
    a.maxv = c + 300;
  }
}

int readAxis(Axis &a) {
  int raw = readAvg(a.pin, STICK_SAMPLES);
  a.filt += (raw - a.filt) * STICK_SMOOTH;
  return (int)lroundf(a.filt);
}

// Положение оси от −100 до 100, без мёртвой зоны.
int axisPercent(Axis &a, int raw) {
  if (raw < a.minv) a.minv = raw;
  if (raw > a.maxv) a.maxv = raw;
  float d = raw - a.center;
  float span = (d >= 0) ? (a.maxv - a.center) : (a.center - a.minv);
  if (span < 1) span = 1;
  float v = d * 100.0f / span;
  if (v > 100) v = 100;
  if (v < -100) v = -100;
  return (int)lroundf(a.invert ? -v : v);
}

// Круглая мёртвая зона: внутри — 0, снаружи ход плавно растёт от 0 до 100.
void applyDeadzone(int px, int py, int &vx, int &vy) {
  float m = sqrtf((float)px * px + (float)py * py);
  if (m < DEADZONE) {
    vx = 0;
    vy = 0;
    return;
  }
  float k = (m - DEADZONE) / (100.0f - DEADZONE) * 100.0f / m;
  vx = constrain((int)lroundf(px * k), -100, 100);
  vy = constrain((int)lroundf(py * k), -100, 100);
}

// ---------- Звук ----------
// Звук генерируется в отдельной задаче на ядре 0, чтобы запись в I2S
// не тормозила экран и стик (они крутятся в loop() на ядре 1).
I2SClass i2s;
volatile float audioFreq = 440.0f;  // Гц, задаёт loop()
volatile float audioVol  = 0.0f;    // 0…1, задаёт loop()
volatile float beepFreq  = 0.0f;    // короткий писк при нажатии кнопки
volatile uint32_t beepUntil = 0;
bool audioReady = false;
int16_t sineTable[256];

void beep(float hz, uint32_t ms) {
  beepFreq = hz;
  beepUntil = millis() + ms;
}

void audioTask(void *) {
  const int N = 256;               // кадров за одну запись
  static int16_t buf[N * 2];       // стерео: левый, правый
  uint32_t phase = 0;
  float vol = 0;
  // Мелодия при старте: до — ми — соль — до, по 150 мс
  const float jingle[] = {523.25f, 659.25f, 783.99f, 1046.5f};
  const uint32_t framesPerNote = AUDIO_RATE * 15 / 100;
  int note = 0;
  uint32_t noteFrames = 0;

  for (;;) {
    float freq, target;
    if (note < 4) {
      freq = jingle[note];
      target = 1.0f;
      noteFrames += N;
      if (noteFrames >= framesPerNote) {
        noteFrames = 0;
        note++;
      }
    } else if ((int32_t)(beepUntil - millis()) > 0) {
      freq = beepFreq;  // писк кнопки поверх тона стика
      target = 1.0f;
    } else {
      freq = audioFreq;
      target = audioVol;
    }
    uint32_t inc = (uint32_t)((double)freq * 4294967296.0 / AUDIO_RATE);
    float step = (target - vol) / N;  // громкость меняется плавно, без щелчков
    for (int i = 0; i < N; i++) {
      vol += step;
      float w = AUDIO_SQUARE ? ((phase & 0x80000000u) ? -32767.0f : 32767.0f)
                             : (float)sineTable[phase >> 24];
      float x = w * vol * AUDIO_VOLUME;
      if (x > 32767.0f) x = 32767.0f;  // выше максимума — не переполнять
      if (x < -32767.0f) x = -32767.0f;
      int16_t s = (int16_t)x;
      buf[2 * i] = s;      // одинаково в оба канала — MAX98357A
      buf[2 * i + 1] = s;  // играет при любом положении вывода SD
      phase += inc;
    }
    i2s.write((uint8_t *)buf, sizeof buf);  // ждёт, пока освободится место
  }
}

void audioInit() {
  pinMode(PIN_AMP_SD, OUTPUT);
  digitalWrite(PIN_AMP_SD, HIGH);  // усилитель включён
  for (int i = 0; i < 256; i++) {
    sineTable[i] = (int16_t)(32767.0f * sinf(2.0f * PI * i / 256.0f));
  }
  i2s.setPins(PIN_I2S_BCLK, PIN_I2S_LRC, PIN_I2S_DIN);
  if (!i2s.begin(I2S_MODE_STD, AUDIO_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
    Serial.println("Audio: I2S init FAILED");
    return;
  }
  audioReady = true;
  xTaskCreatePinnedToCore(audioTask, "audio", 4096, nullptr, 5, nullptr, 0);
  Serial.println("Audio: I2S started, playing jingle");
}

// ---------- Кнопки ----------
struct Button {
  int pin;
  const char *label;
  float beepHz;
  bool down = false;   // нажата (после антидребезга)
  bool pressed = false;  // нажата именно сейчас (один раз на нажатие)
  bool last = false;   // последнее прочитанное состояние
  uint32_t since = 0;  // когда оно последний раз менялось
};

Button buttons[] = {
  {PIN_BTN_L, "L", 698.5f},
  {PIN_BTN_A, "A", 523.3f},     {PIN_BTN_B, "B", 587.3f},
  {PIN_BTN_Y, "Y", 659.3f},
  {PIN_BTN_R, "R", 880.0f},
  {PIN_BTN_X, "X", 1046.5f},  // X — последняя
};
constexpr int BTN_COUNT = sizeof(buttons) / sizeof(buttons[0]);
constexpr uint32_t DEBOUNCE_MS = 20;

void buttonsInit() {
  for (auto &b : buttons) pinMode(b.pin, INPUT_PULLUP);
}

// true — какая-то кнопка нажата или отпущена
bool updateButtons(uint32_t now) {
  bool changed = false;
  for (auto &b : buttons) {
    b.pressed = false;
    bool r = digitalRead(b.pin) == LOW;
    if (r != b.last) {
      b.last = r;
      b.since = now;
    }
    if (r != b.down && now - b.since >= DEBOUNCE_MS) {
      b.down = r;
      changed = true;
      Serial.printf("Button %s %s\n", b.label, r ? "pressed" : "released");
      if (r) {
        b.pressed = true;
        beep(b.beepHz, 80);
      }
    }
  }
  return changed;
}

// Кнопка на этом выводе нажата именно сейчас?
bool buttonPressed(int pin) {
  for (const auto &b : buttons) if (b.pin == pin) return b.pressed;
  return false;
}

// ---------- Яркость подсветки ----------
const uint8_t BL_LEVELS[] = {100, 70, 40, 15};  // %
constexpr int BL_COUNT = sizeof(BL_LEVELS) / sizeof(BL_LEVELS[0]);
int blIndex = 0;

void backlightInit() {
  ledcAttach(PIN_LCD_BL, BL_PWM_FREQ, 8);  // 8 бит: 0…255
}

void setBacklight(int percent) {
  ledcWrite(PIN_LCD_BL, percent * 255 / 100);
}

// «BL 70%» в заголовке экрана
void drawBacklight() {
  char b[16];
  snprintf(b, sizeof b, "BL %d%%", BL_LEVELS[blIndex]);
  lcd.setFont(&fonts::Font2);
  lcd.fillRect(100, 0, 56, 26, TFT_NAVY);
  lcd.setTextColor(TFT_YELLOW);
  lcd.drawString(b, 100, 5);
}

// ---------- Вывод текста ----------
void textLine(int x, int y, int w, const char *s, uint16_t color) {
  lcd.fillRect(x, y, w, 18, TFT_BLACK);
  lcd.setTextColor(color);
  lcd.drawString(s, x, y);
}

// ---------- 1. Цвета ----------
void colorTest() {
  struct Step { uint16_t bg; const char *name; uint16_t fg; };
  const Step steps[] = {
    {TFT_RED, "RED", TFT_WHITE},     {TFT_GREEN, "GREEN", TFT_BLACK},
    {TFT_BLUE, "BLUE", TFT_WHITE},   {TFT_WHITE, "WHITE", TFT_BLACK},
    {TFT_BLACK, "BLACK", TFT_WHITE},
  };
  lcd.setFont(&fonts::FreeSansBold18pt7b);
  lcd.setTextDatum(textdatum_t::middle_center);
  for (const auto &s : steps) {
    lcd.fillScreen(s.bg);
    lcd.setTextColor(s.fg);
    lcd.drawString(s.name, lcd.width() / 2, lcd.height() / 2);
    delay(700);
  }
  lcd.setTextDatum(textdatum_t::top_left);
}

// ---------- 2. Скорость экрана ----------
float fpsTest() {
  const int frames = 30;
  uint32_t t0 = millis();
  for (int i = 0; i < frames; i++) lcd.fillScreen((i & 1) ? TFT_NAVY : TFT_DARKGREEN);
  uint32_t dt = millis() - t0;
  if (dt == 0) dt = 1;
  return frames * 1000.0f / dt;
}

// ---------- 3. Карта ----------
bool sdOk = false;
char sdLine1[64] = "SD: -";
char sdLine2[64] = "";

// Общие провода (SCK, MOSI, MISO) подключены то к экрану (SPI3), то к карте (SPI2).
// Перед работой с картой — busToSd(), после — обязательно busToLcd(),
// иначе экран перестаёт получать данные.
void busToSd() {
  lcd.releaseBus();
  pinMode(PIN_LCD_CS, OUTPUT);
  digitalWrite(PIN_LCD_CS, HIGH);  // экран не слушает, пока работает карта
  SPI.begin(PIN_LCD_SCK, PIN_LCD_MISO, PIN_LCD_MOSI, -1);
}

void busToLcd() {
  SPI.end();
  lcd.initBus();
}

void sdTest() {
  // Карта — на SPI2 (объект SPI), те же провода, что у экрана; у карты свой CS.
  // Вызывать между busToSd() и busToLcd().
  bool mounted = SD.begin(PIN_SD_CS, SPI, SD_FREQ);
  if (!mounted) {  // вторая попытка на низкой частоте
    SD.end();
    mounted = SD.begin(PIN_SD_CS, SPI, 4000000);
  }
  if (!mounted) {
    snprintf(sdLine1, sizeof sdLine1, "SD: card not found");
    snprintf(sdLine2, sizeof sdLine2, "check SD_CS, MISO, FAT32");
    Serial.println("SD: SD.begin() failed");
    return;
  }

  const char *types[] = {"none", "MMC", "SD", "SDHC", "?"};
  uint8_t t = SD.cardType();
  if (t == CARD_NONE) {
    snprintf(sdLine1, sizeof sdLine1, "SD: no card inserted");
    Serial.println("SD: no card");
    return;
  }
  unsigned mb = (unsigned)(SD.cardSize() / (1024ULL * 1024ULL));
  snprintf(sdLine1, sizeof sdLine1, "SD: %s, %u MB", types[t > 3 ? 4 : t], mb);
  Serial.printf("SD: %s, %u MB\n", types[t > 3 ? 4 : t], mb);

  if (!SD_WRITE_TEST) {
    snprintf(sdLine2, sizeof sdLine2, "write test off (SD_WRITE_TEST)");
    sdOk = true;
    return;
  }

  // Скорость: пишем и читаем 256 КБ
  static uint8_t buf[4096];
  for (size_t i = 0; i < sizeof buf; i++) buf[i] = (uint8_t)i;
  const int blocks = 64;

  File f = SD.open("/speed.bin", FILE_WRITE);
  if (!f) {
    snprintf(sdLine2, sizeof sdLine2, "SD: can't write file");
    Serial.println("SD: open for write failed");
    return;
  }
  uint32_t t0 = millis();
  for (int i = 0; i < blocks; i++) f.write(buf, sizeof buf);
  f.close();
  uint32_t tw = millis() - t0;

  f = SD.open("/speed.bin", FILE_READ);
  t0 = millis();
  for (int i = 0; i < blocks; i++) f.read(buf, sizeof buf);
  f.close();
  uint32_t tr = millis() - t0;
  SD.remove("/speed.bin");

  if (tw == 0) tw = 1;
  if (tr == 0) tr = 1;
  unsigned wkb = (unsigned)(blocks * 4UL * 1000UL / tw);
  unsigned rkb = (unsigned)(blocks * 4UL * 1000UL / tr);
  snprintf(sdLine2, sizeof sdLine2, "write %u KB/s, read %u KB/s", wkb, rkb);
  Serial.printf("SD: write %u KB/s, read %u KB/s\n", wkb, rkb);

  File log = SD.open("/console_test.txt", FILE_APPEND);
  if (log) {
    log.printf("boot %lu ms: write %u KB/s, read %u KB/s\n",
               (unsigned long)millis(), wkb, rkb);
    log.close();
  }

  Serial.println("SD: files in /");
  File root = SD.open("/");
  for (File e = root.openNextFile(); e; e = root.openNextFile()) {
    Serial.printf("  %s%s  %u\n", e.name(), e.isDirectory() ? "/" : "", (unsigned)e.size());
  }
  sdOk = true;
}

// ---------- Тач FT6336U ----------
// Регистры: 0x02 — сколько пальцев (0…2); 0x03–0x06 — первый палец, 0x09–0x0C — второй
// (старшие 4 бита X и Y — в 0x03/0x05 и 0x09/0x0B); 0xA3 — номер чипа (у FT6336U 0x64),
// 0xA6 — версия прошивки, 0xA8 — производитель (FocalTech — 0x11).
bool touchOk = false;
uint8_t touchChip = 0, touchFw = 0, touchVendor = 0;
uint32_t touchErrors = 0;
char touchText[40] = "Touch: -";
uint16_t touchColor = TFT_LIGHTGREY;

bool touchReadRegs(uint8_t reg, uint8_t *buf, int n) {
  Wire.beginTransmission(TOUCH_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)TOUCH_ADDR, n) != n) return false;
  for (int i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}

// Кто вообще отвечает на шине — в монитор порта
void touchScan() {
  Serial.print("I2C scan (SDA IO3, SCL IO8):");
  int found = 0;
  for (uint8_t a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      Serial.printf(" 0x%02X", a);
      found++;
    }
  }
  Serial.println(found ? "" : " nothing");
}

bool touchInit() {
  Wire.beginTransmission(TOUCH_ADDR);
  if (Wire.endTransmission() != 0) return false;
  touchReadRegs(0xA3, &touchChip, 1);
  touchReadRegs(0xA6, &touchFw, 1);
  touchReadRegs(0xA8, &touchVendor, 1);
  return true;
}

// Координаты тача (240 × 320 «стоя») → координаты экрана
void touchMap(TouchPoint &p) {
  int x = p.rx, y = p.ry;
  if (TOUCH_SWAP_XY) { int t = x; x = y; y = t; }
  int w = lcd.width(), h = lcd.height();
  if (TOUCH_INVERT_X) x = w - 1 - x;
  if (TOUCH_INVERT_Y) y = h - 1 - y;
  p.x = constrain(x, 0, w - 1);
  p.y = constrain(y, 0, h - 1);
}

// Сколько пальцев (0…2), −1 — ошибка I2C
int touchRead(TouchPoint *pts) {
  uint8_t d[11];  // регистры 0x02…0x0C
  if (!touchReadRegs(0x02, d, 11)) return -1;
  int n = d[0] & 0x0F;
  if (n > 2) n = 0;  // мусор (бывает сразу после включения)
  for (int i = 0; i < n; i++) {
    const uint8_t *p = d + 1 + i * 6;
    pts[i].event = p[0] >> 6;
    pts[i].rx = ((p[0] & 0x0F) << 8) | p[1];
    pts[i].id = p[2] >> 4;
    pts[i].ry = ((p[2] & 0x0F) << 8) | p[3];
    touchMap(pts[i]);
  }
  return n;
}

// Надпись справа в заголовке; перерисовывается, только если поменялась
// force — нарисовать, даже если надпись та же (после перерисовки экрана).
// Без значений по умолчанию: Arduino IDE путается с ними в своих объявлениях функций.
void setTouchStatus(const char *s, uint16_t color, bool force) {
  if (!force && color == touchColor && strcmp(s, touchText) == 0) return;
  if (s != touchText) strncpy(touchText, s, sizeof touchText - 1);
  touchColor = color;
  lcd.setFont(&fonts::Font2);
  lcd.fillRect(160, 0, lcd.width() - 160, 26, TFT_NAVY);
  lcd.setTextColor(touchColor);
  lcd.drawString(touchText, 164, 5);
}

void touchIdleStatus() {
  char b[40];
  if (touchOk) {
    snprintf(b, sizeof b, "Touch OK, chip 0x%02X", touchChip);
    setTouchStatus(b, TFT_GREENYELLOW, false);
  } else {
    setTouchStatus("Touch: no answer", TFT_ORANGE, false);
  }
}


// ---------- Питание: аккумулятор и USB ----------
// АЦП ESP32 меряет относительно своего внутреннего опорного напряжения, а analogReadMilliVolts()
// пересчитывает в милливольты по заводской калибровке. Делители 100k/100k — значит × 2.
float batV = 0, vbusV = 0;

float readHalfVolts(int pin) {
  uint32_t mv = 0;
  for (int i = 0; i < 16; i++) mv += analogReadMilliVolts(pin);
  return mv / 16.0f * 2.0f / 1000.0f;
}

// Примерный заряд Li-ion по напряжению (без нагрузки точнее, под нагрузкой занижает)
int batPercent(float v) {
  static const float V[] = {3.30f, 3.40f, 3.50f, 3.60f, 3.70f, 3.80f, 3.90f, 4.00f, 4.10f, 4.20f};
  static const int   P[] = {0,     3,     7,     15,    30,    48,    63,    78,    90,    100};
  if (v <= V[0]) return 0;
  if (v >= V[9]) return 100;
  for (int i = 1; i < 10; i++) {
    if (v < V[i]) return P[i - 1] + (int)((v - V[i - 1]) / (V[i] - V[i - 1]) * (P[i] - P[i - 1]));
  }
  return 100;
}

void readPower() {
  batV = readHalfVolts(PIN_VBAT);
  vbusV = readHalfVolts(PIN_USB_DET);
}

bool usbPresent() { return vbusV > 3.0f; }  // 5 В от USB → 2,5 В на IO2

void drawPower() {
  char b[40];
  uint16_t color;
  if (batV < 1.0f) {
    snprintf(b, sizeof b, "BAT none%s", usbPresent() ? " USB" : "");
    color = TFT_ORANGE;
  } else {
    snprintf(b, sizeof b, "BAT %.2fV ~%d%%%s", batV, batPercent(batV), usbPresent() ? " USB" : "");
    color = batV >= 3.7f ? TFT_GREEN : batV >= 3.5f ? TFT_YELLOW : TFT_RED;
  }
  textLine(150, 176, 170, b, color);
}

// ---------- 4. Экран с показаниями ----------
float lcdFps = 0;

void drawLayout(float fps) {
  lcd.fillScreen(TFT_BLACK);
  lcd.setFont(&fonts::Font2);
  lcd.fillRect(0, 0, lcd.width(), 26, TFT_NAVY);
  lcd.setTextColor(TFT_WHITE);
  lcd.drawString("Console test", 8, 5);
  drawBacklight();
  setTouchStatus(touchText, touchColor, true);

  char b[64];
  snprintf(b, sizeof b, "LCD %uMHz %.1ffps", (unsigned)(LCD_FREQ / 1000000UL), fps);
  textLine(8, 176, 140, b, TFT_CYAN);
  drawPower();
  textLine(8, 196, 312, sdLine1, sdOk ? TFT_GREEN : TFT_RED);
  textLine(8, 216, 312, sdLine2, sdOk ? TFT_GREEN : TFT_RED);
}

// Ряд квадратиков кнопок справа под данными стика
void drawButtons() {
  lcd.setFont(&fonts::Font2);
  lcd.setTextDatum(textdatum_t::middle_center);
  for (int i = 0; i < BTN_COUNT; i++) {
    int x = 150 + i * 24;
    int y = 150;
    bool on = buttons[i].down;
    lcd.fillRoundRect(x, y, 22, 20, 3, on ? TFT_GREEN : TFT_DARKGREY);
    lcd.setTextColor(on ? TFT_BLACK : TFT_WHITE);
    lcd.drawString(buttons[i].label, x + 11, y + 10);
  }
  lcd.setTextDatum(textdatum_t::top_left);
}

void drawStick(int vx, int vy) {
  const int c = BOX / 2;
  const int r = BOX / 2 - 8;
  stickSpr.fillScreen(TFT_BLACK);
  stickSpr.drawRect(0, 0, BOX, BOX, TFT_DARKGREY);
  stickSpr.drawFastHLine(0, c, BOX, TFT_DARKGREY);
  stickSpr.drawFastVLine(c, 0, BOX, TFT_DARKGREY);
  stickSpr.drawCircle(c, c, r * DEADZONE / 100, TFT_DARKGREY);
  int px = c + vx * r / 100;
  int py = c - vy * r / 100;  // вверх по стику — вверх по экрану
  stickSpr.fillCircle(px, py, 7, (vx || vy) ? TFT_GREEN : TFT_YELLOW);
  stickSpr.pushSprite(10, 34);
}

void drawValues(int rx, int ry, int vx, int vy) {
  char b[48];
  lcd.setFont(&fonts::Font2);
  snprintf(b, sizeof b, "X raw %4d -> %4d", rx, vx);
  textLine(150, 36, 170, b, TFT_WHITE);
  snprintf(b, sizeof b, "Y raw %4d -> %4d", ry, vy);
  textLine(150, 56, 170, b, TFT_WHITE);
  snprintf(b, sizeof b, "X %4d..%4d c%4d", axX.minv, axX.maxv, (int)axX.center);
  textLine(150, 84, 170, b, TFT_LIGHTGREY);
  snprintf(b, sizeof b, "Y %4d..%4d c%4d", axY.minv, axY.maxv, (int)axY.center);
  textLine(150, 104, 170, b, TFT_LIGHTGREY);
  if (audioReady) {
    snprintf(b, sizeof b, "Tone %4d Hz %3d%%", (int)audioFreq, (int)(audioVol * 100));
    textLine(150, 128, 170, b, TFT_YELLOW);
  } else {
    textLine(150, 128, 170, "Audio: I2S failed", TFT_RED);
  }
}

// ---------- Основное ----------
void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n=== Console test: LCD + stick + SD ===");

  backlightInit();
  setBacklight(BL_LEVELS[blIndex]);
  buttonsInit();
  analogReadResolution(12);

  lcd.init();
  lcd.setRotation(LCD_ROTATION);
  Serial.printf("LCD: %d x %d\n", (int)lcd.width(), (int)lcd.height());

  colorTest();
  lcdFps = fpsTest();
  Serial.printf("LCD: %.1f fps full screen at %u MHz\n", lcdFps,
                (unsigned)(LCD_FREQ / 1000000UL));

  lcd.fillScreen(TFT_BLACK);
  lcd.setFont(&fonts::Font2);
  lcd.setTextColor(TFT_WHITE);
  lcd.drawString("SD card test...", 8, 8);
  busToSd();   // провода — карте
  sdTest();
  busToLcd();  // провода — обратно экрану
  Serial.println("Bus back to LCD");

  lcd.drawString("Don't touch the stick: calibrating", 8, 30);
  delay(800);
  calibrateCenter(axX, true);
  calibrateCenter(axY, true);
  Serial.printf("Stick center: X %d, Y %d\n", (int)axX.center, (int)axY.center);

  // Тач: к этому моменту он давно проснулся (ему нужно ~0,3 с после включения)
  Wire.begin(PIN_TP_SDA, PIN_TP_SCL, TOUCH_I2C_FREQ);
  Wire.setTimeOut(20);  // зависшая шина не должна тормозить всё остальное
  touchScan();
  touchOk = touchInit();
  if (touchOk) {
    Serial.printf("Touch: FT6336 at 0x%02X, chip 0x%02X, fw 0x%02X, vendor 0x%02X\n",
                  TOUCH_ADDR, touchChip, touchFw, touchVendor);
  } else {
    Serial.println("Touch: no answer at 0x38 — check level shifter (3.3 V on IO3/IO8), RST, GND");
  }
  touchIdleStatus();

  readPower();
  Serial.printf("Power: BAT %.3f V (~%d%%), VBUS %.2f V -> %s\n", batV, batPercent(batV), vbusV,
                usbPresent() ? "USB" : "no USB");

  stickSpr.setColorDepth(16);
  stickSpr.createSprite(BOX, BOX);
  drawLayout(lcdFps);
  drawButtons();

  audioInit();  // в конце: мелодия = всё запустилось
}

uint32_t lastText = 0;
uint32_t lastLog = 0;

void loop() {
  uint32_t now = millis();
  if (updateButtons(now)) drawButtons();

  // Яркость: R — следующий уровень, L — предыдущий
  if (buttonPressed(PIN_BTN_R) || buttonPressed(PIN_BTN_L)) {
    if (buttonPressed(PIN_BTN_R)) blIndex = (blIndex + 1) % BL_COUNT;
    else blIndex = (blIndex + BL_COUNT - 1) % BL_COUNT;
    setBacklight(BL_LEVELS[blIndex]);
    drawBacklight();
    Serial.printf("Backlight %d%%\n", BL_LEVELS[blIndex]);
  }

  // X держать 1 с — заново найти центр стика (края не сбрасываются)
  static uint32_t menuSince = 0;
  static bool recentered = false;
  const Button &menu = buttons[BTN_COUNT - 1];
  if (menu.down) {
    if (menuSince == 0) menuSince = now;
    if (!recentered && now - menuSince >= 1000) {
      calibrateCenter(axX, false);
      calibrateCenter(axY, false);
      recentered = true;
      beep(1568.0f, 150);
      Serial.printf("Re-center: X %d, Y %d\n", (int)axX.center, (int)axY.center);
    }
  } else {
    menuSince = 0;
    recentered = false;
  }

  int rx = readAxis(axX);
  int ry = readAxis(axY);
  int px = axisPercent(axX, rx);
  int py = axisPercent(axY, ry);
  int vx, vy;
  applyDeadzone(px, py, vx, vy);

  // Стик отпущен — центр медленно подтягивается к месту, где он остановился
  if (vx == 0 && vy == 0) {
    axX.center += (rx - axX.center) * CENTER_TRACK;
    axY.center += (ry - axY.center) * CENTER_TRACK;
  }

  // Звук: высота по Y (±1 октава от 440 Гц), громкость — насколько стик отклонён
  float mag = sqrtf((float)vx * vx + (float)vy * vy);
  if (mag > 100) mag = 100;
  audioFreq = 440.0f * powf(2.0f, vy / 100.0f);
  audioVol = mag / 100.0f;

  drawStick(vx, vy);

  // Тач: опрос 50 раз в секунду
  static uint32_t lastTouch = 0, lastTouchSeen = 0, lastTouchLog = 0, lastTouchRetry = 0;
  static bool touchDirty = false;  // на экране есть точки — потом перерисовать
  static int touchPrev = 0;
  now = millis();
  if (now - lastTouch >= 20) {
    lastTouch = now;
    if (!touchOk) {
      if (now - lastTouchRetry >= 2000) {  // вдруг допаяли на ходу
        lastTouchRetry = now;
        touchOk = touchInit();
        if (touchOk) Serial.printf("Touch: found, chip 0x%02X\n", touchChip);
        touchIdleStatus();
      }
    } else {
      TouchPoint tp[2];
      int n = touchRead(tp);
      if (n < 0) {
        touchErrors++;
        if (touchErrors % 50 == 1) Serial.printf("Touch: I2C read error (%lu)\n", (unsigned long)touchErrors);
        setTouchStatus("Touch: I2C error", TFT_RED, false);
      } else if (n > 0) {
        for (int i = 0; i < n; i++) {
          lcd.fillCircle(tp[i].x, tp[i].y, 3, i == 0 ? TFT_YELLOW : TFT_MAGENTA);
        }
        char b[40];
        if (n == 1) snprintf(b, sizeof b, "T %3d,%3d", tp[0].x, tp[0].y);
        else snprintf(b, sizeof b, "T %3d,%3d %3d,%3d", tp[0].x, tp[0].y, tp[1].x, tp[1].y);
        setTouchStatus(b, TFT_WHITE, false);
        if (touchPrev == 0) beep(1318.5f, 30);  // щелчок при касании
        if (now - lastTouchLog >= 100) {
          lastTouchLog = now;
          for (int i = 0; i < n; i++) {
            Serial.printf("Touch %d: raw %3d,%3d -> x %3d y %3d\n", tp[i].id, tp[i].rx, tp[i].ry,
                          tp[i].x, tp[i].y);
          }
        }
        touchDirty = true;
        lastTouchSeen = now;
      } else {
        if (touchPrev > 0) touchIdleStatus();
        if (touchDirty && now - lastTouchSeen >= 1500) {  // убрать нарисованное
          touchDirty = false;
          drawLayout(lcdFps);
          drawButtons();
          lastText = 0;  // значения стика нарисуются сразу
        }
      }
      touchPrev = n > 0 ? n : 0;
    }
  }

  // Питание: два раза в секунду на экран, раз в 2 с в монитор порта
  static uint32_t lastPower = 0, lastPowerLog = 0;
  now = millis();
  if (now - lastPower >= 500) {
    lastPower = now;
    readPower();
    drawPower();
    if (now - lastPowerLog >= 2000) {
      lastPowerLog = now;
      Serial.printf("Power: BAT %.3f V (~%d%%), VBUS %.2f V -> %s\n", batV, batPercent(batV), vbusV,
                    usbPresent() ? "USB" : "no USB");
    }
  }

  now = millis();
  if (now - lastText >= 100) {
    lastText = now;
    drawValues(rx, ry, vx, vy);
  }
  if (now - lastLog >= 250) {
    lastLog = now;
    Serial.printf("X raw %4d -> %4d | Y raw %4d -> %4d\n", rx, vx, ry, vy);
  }
  delay(15);
}
