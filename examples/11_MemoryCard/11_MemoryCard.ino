// Example 11. Memory card: files on the microSD card
//
// The screen shows whether a card is in the slot, its size, the files in its main folder
// and the last lines of the file /kodeck/notes.txt.
//   A      add a line to /kodeck/notes.txt
//   B      show the picture /kodeck/picture.png (.jpg and .bmp also work), up to 320 x 240
//   START  read the card again (after you put a card in)
//
// This example writes only into the kodeck folder on the card, and only when you press A.
// The card must be formatted as FAT32.

#include <Kodeck.h>

const int MAX_FILES = 12;
String files[MAX_FILES];
int fileCount = 0;
bool hasCard = false;
uint32_t cardMB = 0;
String notes;
bool showingPicture = false;
String message;

const char* NOTES = "/kodeck/notes.txt";
const char* PICTURES[] = {"/kodeck/picture.png", "/kodeck/picture.jpg", "/kodeck/picture.bmp"};

void readCard() {
  hasCard = kodeck.card.begin();  // keep the card for several calls in a row: faster
  if (hasCard) {
    cardMB = kodeck.card.sizeMB();
    fileCount = kodeck.card.list("/", files, MAX_FILES);
    notes = kodeck.card.readText(NOTES, 2000);
  }
  kodeck.card.end();  // give the wires back to the screen
}

void addLine() {
  String line = "Written " + String(millis() / 1000) + " s after switching on\n";
  if (kodeck.card.appendText(NOTES, line)) {
    notes = kodeck.card.readText(NOTES, 2000);
    message = "Line added";
  } else {
    message = "Could not write to the card";
  }
}

void showPicture() {
  kodeck.screen.fillScreen(BLACK);
  bool found = false;
  kodeck.card.begin();
  for (const char* path : PICTURES) {
    if (kodeck.card.drawImage(path)) {
      found = true;
      break;
    }
  }
  kodeck.card.end();
  if (found) showingPicture = true;
  else message = "No picture.png in the kodeck folder";
}

// The last `lines` lines of a text, so the newest notes are always visible
String lastLines(const String& text, int lines) {
  int pos = text.length() - 1;
  if (pos >= 0 && text[pos] == '\n') pos--;
  while (pos >= 0) {
    if (text[pos] == '\n' && --lines == 0) break;
    pos--;
  }
  return text.substring(pos + 1);
}

void setup() {
  kodeck.begin();
  readCard();
}

void loop() {
  if (showingPicture) {
    // the picture stays on the screen until any button is pressed
    for (int b = 0; b < BUTTON_COUNT; b++) {
      if (kodeck.pressed((KodeckButton)b)) showingPicture = false;
    }
    kodeck.show();
    return;
  }

  if (kodeck.pressed(BUTTON_START)) {
    message = "";
    readCard();
  }
  if (hasCard && kodeck.pressed(BUTTON_A)) addLine();
  if (hasCard && kodeck.pressed(BUTTON_B)) {
    showPicture();
    if (showingPicture) {
      kodeck.show();
      return;
    }
  }

  auto& g = kodeck.screen;
  g.fillScreen(NAVY);
  g.setTextColor(WHITE);
  g.drawString("Kodeck memory card", 8, 6);

  if (!hasCard) {
    g.setTextColor(ORANGE);
    g.drawString("No card found.", 8, 40);
    g.setTextColor(WHITE);
    g.drawString("Put a FAT32 microSD card into the slot", 8, 60);
    g.drawString("and press START.", 8, 72);
    kodeck.show();
    return;
  }

  g.setTextColor(GREY);
  g.setCursor(180, 6);
  g.printf("card %lu MB", (unsigned long)cardMB);

  // Files in the main folder
  g.setTextColor(CYAN);
  g.drawString("Files in /", 8, 28);
  g.setTextColor(WHITE);
  for (int i = 0; i < fileCount; i++) {
    g.drawString(files[i].substring(0, 24), 8, 44 + i * 12);
  }
  if (fileCount == 0) g.drawString("(empty)", 8, 44);

  // The newest lines of notes.txt
  g.setTextColor(CYAN);
  g.drawString("notes.txt", 168, 28);
  g.setTextColor(YELLOW);
  g.setTextWrap(false);
  String last = lastLines(notes, 8);
  int y = 44;
  int start = 0;
  while (start < (int)last.length() && y < 200) {
    int end = last.indexOf('\n', start);
    if (end < 0) end = last.length();
    g.drawString(last.substring(start, min(end, start + 24)), 168, y);
    y += 12;
    start = end + 1;
  }
  if (notes.length() == 0) g.drawString("(no notes yet)", 168, 44);

  g.setTextColor(ORANGE);
  g.drawString(message, 8, 204);
  g.setTextColor(GREY);
  g.drawString("A add line   B picture   START read again", 8, 224);
  kodeck.show();
}
