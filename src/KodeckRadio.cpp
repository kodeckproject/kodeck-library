// Kodeck library: radio between consoles over ESP-NOW (broadcast, no pairing needed).
#include "KodeckRadio.h"

#include <WiFi.h>
#include <esp_mac.h>
#include <esp_now.h>
#include <esp_wifi.h>

namespace {
// Every packet starts with this header. Packets of other programs or other games are ignored.
struct __attribute__((packed)) Header {
  uint16_t magic;  // "KD"
  uint16_t game;   // short hash of the game name
  uint32_t from;   // sender's number
  uint8_t kind;    // data or "I am here"
  uint8_t len;     // payload bytes
};
constexpr uint16_t MAGIC = 0x4B44;
constexpr uint8_t KIND_DATA = 0;
constexpr uint8_t KIND_HELLO = 1;
constexpr uint32_t PLAYER_TIMEOUT_MS = 2000;
constexpr uint32_t HELLO_EVERY_MS = 500;
const uint8_t BROADCAST[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

struct Slot {
  uint32_t from;
  uint8_t len;
  uint8_t data[KodeckRadio::MAX_MESSAGE];
};
constexpr int QUEUE = 16;
Slot queue[QUEUE];
int qHead = 0, qTail = 0;
uint32_t dropped = 0;

struct Peer {
  uint32_t id;
  uint32_t seen;
};
Peer peers[KodeckRadio::MAX_PLAYERS];

portMUX_TYPE radioMux = portMUX_INITIALIZER_UNLOCKED;
uint16_t gameTag = 0;
uint32_t myId = 0;

uint16_t hashName(const char* s) {  // FNV-1a, folded to 16 bits
  uint32_t h = 2166136261u;
  while (s && *s) {
    h ^= (uint8_t)*s++;
    h *= 16777619u;
  }
  return (uint16_t)(h ^ (h >> 16));
}

void notePeer(uint32_t id, uint32_t now) {  // inside radioMux
  int freeSlot = -1, oldest = 0;
  for (int i = 0; i < KodeckRadio::MAX_PLAYERS; i++) {
    if (peers[i].id == id) {
      peers[i].seen = now;
      return;
    }
    if (peers[i].id == 0 && freeSlot < 0) freeSlot = i;
    if (peers[i].seen < peers[oldest].seen) oldest = i;
  }
  int i = freeSlot >= 0 ? freeSlot : oldest;
  peers[i].id = id;
  peers[i].seen = now;
}

// Called by the Wi-Fi task for every packet that arrives
void onReceive(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  (void)info;
  if (len < (int)sizeof(Header)) return;
  Header h;
  memcpy(&h, data, sizeof h);
  if (h.magic != MAGIC || h.game != gameTag || h.from == myId) return;
  if (h.len > KodeckRadio::MAX_MESSAGE || (int)(sizeof(Header) + h.len) > len) return;
  uint32_t now = millis();
  portENTER_CRITICAL(&radioMux);
  notePeer(h.from, now);
  if (h.kind == KIND_DATA) {
    int next = (qHead + 1) % QUEUE;
    if (next == qTail) {
      dropped++;
    } else {
      Slot& s = queue[qHead];
      s.from = h.from;
      s.len = h.len;
      memcpy(s.data, data + sizeof(Header), h.len);
      qHead = next;
    }
  }
  portEXIT_CRITICAL(&radioMux);
}
}  // namespace

bool KodeckRadio::begin(const char* game, uint8_t channel) {
  gameTag = hashName(game);
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  _id = myId = ((uint32_t)mac[2] << 24) | ((uint32_t)mac[3] << 16) | ((uint32_t)mac[4] << 8) | mac[5];

  if (_ok) return true;  // a second begin() only changes the game name

  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();  // do not join a saved network: it would move the radio to another channel
  esp_wifi_set_channel(constrain(channel, 1, 13), WIFI_SECOND_CHAN_NONE);

  if (esp_now_init() != ESP_OK) return false;
  esp_now_register_recv_cb(onReceive);

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, BROADCAST, 6);
  peer.channel = 0;  // the current channel
  peer.ifidx = WIFI_IF_STA;
  peer.encrypt = false;
  if (!esp_now_is_peer_exist(BROADCAST) && esp_now_add_peer(&peer) != ESP_OK) return false;

  _ok = true;
  sendRaw(KIND_HELLO, nullptr, 0);
  _lastHello = millis();
  return true;
}

bool KodeckRadio::sendRaw(uint8_t kind, const void* data, size_t len) {
  if (!_ok || len > MAX_MESSAGE) return false;
  uint8_t buf[sizeof(Header) + MAX_MESSAGE];
  Header h{MAGIC, gameTag, _id, kind, (uint8_t)len};
  memcpy(buf, &h, sizeof h);
  if (len) memcpy(buf + sizeof h, data, len);
  return esp_now_send(BROADCAST, buf, sizeof h + len) == ESP_OK;
}

bool KodeckRadio::send(const void* data, size_t len) { return sendRaw(KIND_DATA, data, len); }

bool KodeckRadio::receive(void* data, size_t maxLen, size_t* len, uint32_t* from) {
  if (!_ok) return false;
  bool got = false;
  portENTER_CRITICAL(&radioMux);
  if (qTail != qHead) {
    Slot& s = queue[qTail];
    size_t n = s.len < maxLen ? s.len : maxLen;
    memcpy(data, s.data, n);
    if (len) *len = s.len;
    if (from) *from = s.from;
    qTail = (qTail + 1) % QUEUE;
    got = true;
  }
  portEXIT_CRITICAL(&radioMux);
  return got;
}

int KodeckRadio::players() const {
  if (!_ok) return 0;
  uint32_t now = millis();
  int n = 0;
  portENTER_CRITICAL(&radioMux);
  for (const Peer& p : peers) {
    if (p.id && now - p.seen < PLAYER_TIMEOUT_MS) n++;
  }
  portEXIT_CRITICAL(&radioMux);
  return n;
}

uint32_t KodeckRadio::player(int i) const {
  if (!_ok) return 0;
  uint32_t now = millis(), id = 0;
  portENTER_CRITICAL(&radioMux);
  for (const Peer& p : peers) {
    if (p.id && now - p.seen < PLAYER_TIMEOUT_MS && i-- == 0) {
      id = p.id;
      break;
    }
  }
  portEXIT_CRITICAL(&radioMux);
  return id;
}

uint32_t KodeckRadio::lost() const { return dropped; }

void KodeckRadio::update() {
  if (!_ok) return;
  uint32_t now = millis();
  if (now - _lastHello >= HELLO_EVERY_MS) {
    _lastHello = now;
    sendRaw(KIND_HELLO, nullptr, 0);
  }
}
