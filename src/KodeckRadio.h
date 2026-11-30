// Kodeck library: radio between consoles (ESP-NOW), without a router or the internet.
//
//   kodeck.radio.begin("DUEL");        // only consoles running the same game name hear each other
//   kodeck.radio.send(myMessage);      // to every console nearby with the same game name
//   while (kodeck.radio.receive(msg, &from)) { ... }   // messages that have arrived
//   kodeck.radio.players();            // how many other consoles are nearby right now
//
// A message is any struct up to 200 bytes. Both consoles must use the same struct.
// Radio messages can get lost: send important things more than once,
// or keep sending the current state several times per second.
#pragma once

#include <Arduino.h>

class KodeckRadio {
 public:
  static constexpr size_t MAX_MESSAGE = 200;  // bytes
  static constexpr int MAX_PLAYERS = 8;

  // game: any short name; channel: Wi-Fi channel 1 ... 13 (all consoles must use the same one)
  bool begin(const char* game, uint8_t channel = 1);
  bool ok() const { return _ok; }

  bool send(const void* data, size_t len);
  template <typename T>
  bool send(const T& message) { return send(&message, sizeof(T)); }

  // Takes the oldest message that has arrived. Returns false when there are none.
  // len: how many bytes the message had; from: number of the console that sent it.
  bool receive(void* data, size_t maxLen, size_t* len = nullptr, uint32_t* from = nullptr);
  template <typename T>
  bool receive(T& message, uint32_t* from = nullptr) {
    size_t len = 0;
    while (receive(&message, sizeof(T), &len, from)) {
      if (len == sizeof(T)) return true;  // skip messages of another size
    }
    return false;
  }

  uint32_t id() const { return _id; }  // this console's number (from its radio address)
  int players() const;                 // other consoles with the same game heard in the last 2 s
  uint32_t player(int i) const;        // number of one of them, i = 0 ... players() - 1
  uint32_t lost() const;               // messages dropped because the queue was full

  void update();  // called by kodeck.show(): says "I am here" twice per second

 private:
  bool sendRaw(uint8_t kind, const void* data, size_t len);
  bool _ok = false;
  uint32_t _id = 0;
  uint32_t _lastHello = 0;
};
