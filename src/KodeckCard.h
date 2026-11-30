// Kodeck library: the microSD memory card.
//
//   kodeck.card.ok()                                   is a card in the slot?
//   kodeck.card.writeText("/kodeck/notes.txt", "Hi")   replaces the file (folders are made for you)
//   kodeck.card.appendText("/kodeck/log.txt", "Level 2\n")
//   String s = kodeck.card.readText("/kodeck/notes.txt")
//   kodeck.card.drawImage("/kodeck/title.png")         a .png, .jpg or .bmp file onto kodeck.screen
//   kodeck.card.list("/", names, 10)                   names of the files in a folder
//
// The card and the screen share the same wires, so they take turns: every call above
// borrows the wires, does its work and gives them back to the screen. A call takes a
// moment (the card wakes up each time), so use the card between levels or on a button
// press, not in every frame. For many files in a row, see begin() and end().
//
// The card must be formatted as FAT32. The library never formats a card.
#pragma once

#include <Arduino.h>

class KodeckCard {
 public:
  bool ok();                                        // true: a card is in the slot and readable
  uint32_t sizeMB();                                // card size, megabytes (0: no card)
  uint32_t usedMB();                                // space taken by files, megabytes

  bool exists(const char* path);
  bool writeText(const char* path, const String& text);   // replace the file
  bool appendText(const char* path, const String& text);  // add to the end of the file
  String readText(const char* path, size_t maxBytes = 16384);  // "" if there is no such file
  bool remove(const char* path);                    // delete a file
  bool makeFolder(const char* path);                // folders inside folders are made too
  int list(const char* folder, String names[], int maxNames);  // returns how many were found
  bool drawImage(const char* path, int x = 0, int y = 0);      // onto kodeck.screen

  // Advanced: keep the card for many calls in a row (much faster than one by one).
  // While the card holds the wires the screen does not update; kodeck.show() calls end().
  bool begin();
  void end();
  bool busy() const { return _session; }

 private:
  bool mount();
  void unmount();
  bool take();      // mount for one call, unless begin() already did
  void give();
  bool _session = false;
  bool _mounted = false;
  uint32_t _failedAt = 0;  // after a failed attempt, answer "no card" quickly for a while
};
