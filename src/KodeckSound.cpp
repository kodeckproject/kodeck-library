// Kodeck library: sound effects through the MAX98357A amplifier (I2S).
// Up to 4 sounds play at the same time; a separate task on core 0 mixes them.
// Kodeck.h (LovyanGFX) goes first: with ESP32 core 4.x, ESP_I2S.h defines i2s_port_t as a macro,
// and LovyanGFX declared before it avoids a clash.
#include "Kodeck.h"

#include <ESP_I2S.h>

namespace {
enum : uint8_t { WAVE_SQUARE, WAVE_NOISE };

struct Voice {
  bool active = false;
  uint8_t wave = WAVE_SQUARE;
  float f0 = 0, f1 = 0;  // frequency at the start and at the end, Hz
  float vol = 0;
  uint32_t len = 0, pos = 0;
  uint32_t phase = 0;
  uint16_t lfsr = 0xACE1;
  int8_t noise = 1;
  uint32_t gen = 0;  // changes every time a new sound starts in this voice
};

constexpr int VOICES = 4;
Voice voices[VOICES];
portMUX_TYPE audioMux = portMUX_INITIALIZER_UNLOCKED;
I2SClass i2s;
volatile float master = 0.6f;

void audioTask(void*) {
  const int N = 256;
  static int16_t buf[N * 2];
  Voice local[VOICES];
  for (;;) {
    portENTER_CRITICAL(&audioMux);
    memcpy(local, voices, sizeof local);
    portEXIT_CRITICAL(&audioMux);

    const float rate = kd::AUDIO_RATE;
    for (int i = 0; i < N; i++) {
      float mix = 0;
      for (int k = 0; k < VOICES; k++) {
        Voice& v = local[k];
        if (!v.active) continue;
        float t = (float)v.pos / v.len;
        float f = v.f0 + (v.f1 - v.f0) * t;
        float env = v.vol * (1.0f - t);
        uint32_t inc = (uint32_t)(f * (4294967296.0f / rate));
        uint32_t prev = v.phase;
        v.phase += inc;
        float s;
        if (v.wave == WAVE_SQUARE) {
          s = (v.phase & 0x80000000u) ? -1.0f : 1.0f;
        } else {
          if (v.phase < prev) {  // a new random level at frequency f
            v.lfsr = (v.lfsr >> 1) ^ (uint16_t)(-(int16_t)(v.lfsr & 1u) & 0xB400u);
            v.noise = (v.lfsr & 1u) ? 1 : -1;
          }
          s = v.noise;
        }
        mix += s * env;
        if (++v.pos >= v.len) v.active = false;
      }
      float x = mix * 0.5f * master * 32767.0f;
      if (x > 32767.0f) x = 32767.0f;
      if (x < -32767.0f) x = -32767.0f;
      buf[2 * i] = buf[2 * i + 1] = (int16_t)x;
    }

    portENTER_CRITICAL(&audioMux);
    for (int k = 0; k < VOICES; k++) {
      if (voices[k].gen == local[k].gen) {  // nobody restarted this voice meanwhile
        voices[k].pos = local[k].pos;
        voices[k].phase = local[k].phase;
        voices[k].lfsr = local[k].lfsr;
        voices[k].noise = local[k].noise;
        voices[k].active = local[k].active;
      }
    }
    portEXIT_CRITICAL(&audioMux);

    i2s.write((uint8_t*)buf, sizeof buf);
  }
}
}  // namespace

bool KodeckSound::begin() {
  if (_ok) return true;
  i2s.setPins(kd::PIN_I2S_BCLK, kd::PIN_I2S_LRC, kd::PIN_I2S_DIN);
  if (!i2s.begin(I2S_MODE_STD, kd::AUDIO_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) return false;
  _ok = true;
  digitalWrite(kd::PIN_AMP_SD, _muted ? LOW : HIGH);
  xTaskCreatePinnedToCore(audioTask, "kodeck-audio", 4096, nullptr, 5, nullptr, 0);
  return true;
}

void KodeckSound::play(uint8_t wave, float f0, float f1, int ms, float volume) {
  if (!_ok || _muted || ms <= 0) return;
  uint32_t len = kd::AUDIO_RATE * (uint32_t)ms / 1000;
  if (!len) return;
  portENTER_CRITICAL(&audioMux);
  int best = 0;
  uint32_t bestLeft = UINT32_MAX;
  for (int i = 0; i < VOICES; i++) {  // a free voice, or the one that ends soonest
    if (!voices[i].active) {
      best = i;
      break;
    }
    uint32_t left = voices[i].len - voices[i].pos;
    if (left < bestLeft) {
      bestLeft = left;
      best = i;
    }
  }
  Voice& v = voices[best];
  v.wave = wave;
  v.f0 = f0;
  v.f1 = f1;
  v.vol = constrain(volume, 0.0f, 1.0f);
  v.len = len;
  v.pos = 0;
  v.phase = 0;
  v.gen++;
  v.active = true;
  portEXIT_CRITICAL(&audioMux);
}

void KodeckSound::beep(float freq, int ms, float volume) { play(WAVE_SQUARE, freq, freq, ms, volume); }

void KodeckSound::slide(float fromFreq, float toFreq, int ms, float volume) {
  play(WAVE_SQUARE, fromFreq, toFreq, ms, volume);
}

void KodeckSound::noise(int ms, float volume) { play(WAVE_NOISE, 2500, 200, ms, volume); }

void KodeckSound::stop() {
  portENTER_CRITICAL(&audioMux);
  for (int i = 0; i < VOICES; i++) {
    voices[i].active = false;
    voices[i].gen++;
  }
  portEXIT_CRITICAL(&audioMux);
}

void KodeckSound::mute(bool on) {
  _muted = on;
  if (on) stop();
  digitalWrite(kd::PIN_AMP_SD, on ? LOW : HIGH);  // a muted amplifier draws almost no current
}

void KodeckSound::setVolume(float volume) { master = constrain(volume, 0.0f, 1.0f); }
