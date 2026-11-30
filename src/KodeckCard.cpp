// Kodeck library: the microSD memory card.
//
// The card slot sits on the display module and uses the display's wires (SCK, MOSI, MISO)
// with its own chip select. The display runs on SPI2; the card gets SPI3 on the same pins.
// Before the card works, the display lets go of the wires; afterwards it takes them back.
// The same switching runs on the test bench in ConsoleTest and in the NES emulator.

#include <SD.h>  // before Kodeck.h: LovyanGFX then learns to read pictures from files
#include <SPI.h>

#include "Kodeck.h"

namespace {
SPIClass cardSpi(HSPI);  // SPI3
constexpr uint32_t CARD_FREQ = 20000000;
constexpr uint32_t CARD_FREQ_SLOW = 4000000;  // second try: long wires, slow cards
constexpr uint32_t RETRY_MS = 3000;           // after "no card", try again only after this pause

void wiresToCard() {
  kodeck.lcd.waitDMA();
  kodeck.lcd.releaseBus();
  pinMode(kd::PIN_LCD_CS, OUTPUT);
  digitalWrite(kd::PIN_LCD_CS, HIGH);  // the display must not listen to the card's traffic
  cardSpi.begin(kd::PIN_LCD_SCK, kd::PIN_LCD_MISO, kd::PIN_LCD_MOSI, -1);
}

void wiresToScreen() {
  cardSpi.end();
  pinMode(kd::PIN_SD_CS, OUTPUT);
  digitalWrite(kd::PIN_SD_CS, HIGH);  // the card must not listen to the display's traffic
  kodeck.lcd.initBus();
}

bool hasExt(const char* path, const char* ext) {
  size_t n = strlen(path), e = strlen(ext);
  return n >= e && strcasecmp(path + n - e, ext) == 0;
}

// Makes every folder of `path` up to `upto` characters: "/a/b/c.txt" with upto at the last
// slash makes "/a" and "/a/b".
bool makeFolders(const char* path, size_t upto) {
  String p(path);
  if (upto > p.length()) upto = p.length();
  for (size_t i = 1; i <= upto; i++) {
    if (i == upto || p[i] == '/') {
      String part = p.substring(0, i);
      if (part.length() > 1 && !SD.exists(part) && !SD.mkdir(part)) return false;
    }
  }
  return true;
}

bool makeParents(const char* path) {
  const char* slash = strrchr(path, '/');
  if (!slash || slash == path) return true;  // in the root folder
  return makeFolders(path, slash - path);
}
}  // namespace

bool KodeckCard::mount() {
  if (_mounted) return true;
  if (_failedAt && millis() - _failedAt < RETRY_MS) return false;
  wiresToCard();
  _mounted = SD.begin(kd::PIN_SD_CS, cardSpi, CARD_FREQ, "/sd", 5, false);
  if (!_mounted) {
    SD.end();
    _mounted = SD.begin(kd::PIN_SD_CS, cardSpi, CARD_FREQ_SLOW, "/sd", 5, false);
  }
  if (!_mounted) {
    SD.end();
    wiresToScreen();
    _failedAt = millis() | 1;
    return false;
  }
  _failedAt = 0;
  return true;
}

void KodeckCard::unmount() {
  if (!_mounted) return;
  SD.end();
  wiresToScreen();
  _mounted = false;
}

bool KodeckCard::take() {
  return _session ? _mounted : mount();
}

void KodeckCard::give() {
  if (!_session) unmount();
}

bool KodeckCard::begin() {
  if (_session) return true;
  _session = mount();
  return _session;
}

void KodeckCard::end() {
  _session = false;
  unmount();
}

bool KodeckCard::ok() {
  bool r = take();
  give();
  return r;
}

uint32_t KodeckCard::sizeMB() {
  if (!take()) return 0;
  uint32_t mb = (uint32_t)(SD.cardSize() / (1024ULL * 1024ULL));
  give();
  return mb;
}

uint32_t KodeckCard::usedMB() {
  if (!take()) return 0;
  uint32_t mb = (uint32_t)(SD.usedBytes() / (1024ULL * 1024ULL));
  give();
  return mb;
}

bool KodeckCard::exists(const char* path) {
  if (!take()) return false;
  bool r = SD.exists(path);
  give();
  return r;
}

bool KodeckCard::writeText(const char* path, const String& text) {
  if (!take()) return false;
  bool r = false;
  if (makeParents(path)) {
    File f = SD.open(path, FILE_WRITE);
    if (f) {
      r = f.print(text) == text.length();
      f.close();
    }
  }
  give();
  return r;
}

bool KodeckCard::appendText(const char* path, const String& text) {
  if (!take()) return false;
  bool r = false;
  if (makeParents(path)) {
    File f = SD.open(path, FILE_APPEND);
    if (f) {
      r = f.print(text) == text.length();
      f.close();
    }
  }
  give();
  return r;
}

String KodeckCard::readText(const char* path, size_t maxBytes) {
  String s;
  if (!take()) return s;
  File f = SD.open(path, FILE_READ);
  if (f && !f.isDirectory()) {
    size_t size = f.size();
    s.reserve(size < maxBytes ? size : maxBytes);
    char buf[256];
    while (s.length() < maxBytes) {
      size_t want = maxBytes - s.length();
      if (want > sizeof buf) want = sizeof buf;
      int n = f.read((uint8_t*)buf, want);
      if (n <= 0) break;
      s.concat(buf, n);
    }
  }
  if (f) f.close();
  give();
  return s;
}

bool KodeckCard::remove(const char* path) {
  if (!take()) return false;
  bool r = SD.remove(path);
  give();
  return r;
}

bool KodeckCard::makeFolder(const char* path) {
  if (!take()) return false;
  bool r = makeFolders(path, strlen(path));
  give();
  return r;
}

int KodeckCard::list(const char* folder, String names[], int maxNames) {
  if (!take()) return 0;
  int n = 0;
  File d = SD.open(folder);
  if (d && d.isDirectory()) {
    while (n < maxNames) {
      File f = d.openNextFile();
      if (!f) break;
      names[n] = f.name();
      if (f.isDirectory()) names[n] += "/";  // folders end with a slash
      n++;
      f.close();
    }
  }
  if (d) d.close();
  give();
  return n;
}

bool KodeckCard::drawImage(const char* path, int x, int y) {
  if (!take()) return false;
  auto& g = kodeck.screen;
  bool r = false;
  if (hasExt(path, ".png")) r = g.drawPngFile(SD, path, x, y);
  else if (hasExt(path, ".jpg") || hasExt(path, ".jpeg")) r = g.drawJpgFile(SD, path, x, y);
  else if (hasExt(path, ".bmp")) r = g.drawBmpFile(SD, path, x, y);
  give();
  return r;
}
