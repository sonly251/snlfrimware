#pragma once
// Звуки змейки, танков и гонок. Всё считается платой, файлы на SD не нужны.
#define GS_RATE 22050
enum { GS_BITE1, GS_BITE2, GS_SHOT, GS_HIT, GS_BOOM, GS_PING, GS_BUMP, GS_N };
static int16_t* gsClip[GS_N];
static uint32_t gsLen[GS_N];

static float gsNoise() {
  static uint32_t r = 0x9E3779B9;
  r ^= r << 13; r ^= r >> 17; r ^= r << 5;
  return (int32_t)r / 2147483648.0f;
}

static void gsMake(int id) {
  static const float dur[GS_N] = { 0.34f, 0.34f, 0.5f, 0.3f, 1.2f, 0.22f, 0.18f };
  const uint32_t n = (uint32_t)(dur[id] * GS_RATE);
  int16_t* d = (int16_t*)ps_malloc(n * 2);
  if (!d) return;
  float lp = 0, hp = 0, grain = 0, gain = 0, ph = 0;
  for (uint32_t i = 0; i < n; i++) {
    const float t = (float)i / GS_RATE, w = gsNoise();
    float v = 0;
    lp += (w - lp) * 0.08f;
    hp = w - lp;
    switch (id) {
      case GS_BITE1: case GS_BITE2: {          // хруст: щелчок укуса, россыпь трещинок, второе жевание
        const float k = id == GS_BITE1 ? 1.0f : 1.15f;
        const bool chew1 = t < 0.13f * k, chew2 = t > 0.19f * k && t < 0.29f * k;
        if ((chew1 || chew2) && gsNoise() > 0.985f) { grain = 1; gain = 0.45f + 0.55f * fabsf(gsNoise()); }
        v = hp * grain * gain * (chew2 ? 0.55f : 1.0f);
        grain *= 0.975f;
        v += hp * expf(-t * 160) * 0.9f;                          // первый «хрясь»
        if (chew1) v += lp * 1.8f * sinf(3.1416f * t / (0.13f * k));   // сочная мякоть
        break;
      }
      case GS_SHOT:
        ph += (45 + 140 * expf(-t * 14)) / GS_RATE;
        v = w * expf(-t * 45) + sinf(ph * 6.2832f) * expf(-t * 7) + lp * 2.5f * expf(-t * 8);
        break;
      case GS_HIT:                             // лязг брони
        v = (sinf(t * 6.2832f * 523) + sinf(t * 6.2832f * 1187) * 0.7f + sinf(t * 6.2832f * 1933) * 0.5f) * 0.4f * expf(-t * 16) + w * expf(-t * 60);
        break;
      case GS_BOOM:
        ph += (30 + 60 * expf(-t * 5)) / GS_RATE;
        v = lp * 4.0f * expf(-t * 3.2f) + sinf(ph * 6.2832f) * 0.7f * expf(-t * 4) + (gsNoise() > 0.99f ? w : 0) * expf(-t * 2.5f) + w * expf(-t * 30);
        break;
      case GS_PING:                            // рикошет
        ph += (2600 - 6000 * t) / GS_RATE;
        v = sinf(ph * 6.2832f) * 0.7f * expf(-t * 14) + w * expf(-t * 120);
        break;
      default:                                 // удар кузовами
        v = lp * 3.0f * expf(-t * 25) + sinf(t * 6.2832f * 90) * expf(-t * 20);
        break;
    }
    d[i] = (int16_t)(constrain(v, -1.0f, 1.0f) * 30000);
  }
  gsClip[id] = d; gsLen[id] = n;
}

static void gsPlay(int voice, int id) {
  audioBegin();
  if (!gsClip[id]) gsMake(id);
  if (gsClip[id]) sfxClipPlay(voice, gsClip[id], gsLen[id], GS_RATE, false);
}

// ---------- мотор (танк / машина) ----------
static volatile float gsRev = 0, gsSkid = 0;
static volatile bool gsTank = false;
static volatile uint32_t gsSeen = 0;

static void gsEngineMix(int16_t* blk, uint32_t gain) {
  static float rev = 0, ph = 0, ph2 = 0, lp = 0, clank = 0, clankT = 0, skid = 0, lo = 0, band = 0;
  // игра перестала обновлять (пауза, выход, итоги) - мотор замолкает сам
  if (millis() - gsSeen > 150) { audioExtraMix = nullptr; return; }
  const bool tank = gsTank;
  const float dt = 1.0f / AUDIO_SAMPLE_RATE;
  for (int i = 0; i < AUDIO_BLOCK_FRAMES; i++) {
    rev += (gsRev - rev) * 0.00025f;
    skid += (gsSkid - skid) * 0.0008f;
    const float w = gsNoise();
    lp += (w - lp) * 0.04f;
    const float f = tank ? 34 + 38 * rev : 55 + 150 * rev;   // частота вспышек
    ph += f * dt;        if (ph >= 1) ph -= 1;
    ph2 += f * 0.5f * dt; if (ph2 >= 1) ph2 -= 1;
    const float pulse = expf(-ph * 6.0f);
    float v = (pulse - 0.17f) * 0.8f + (ph2 - 0.5f) * 0.35f + lp * pulse * (tank ? 3.0f : 1.6f);
    v *= 0.45f + 0.35f * rev;
    if (tank && rev > 0.05f) {                 // лязг гусениц
      clankT += dt * (6 + 16 * rev);
      if (clankT >= 1) { clankT -= 1; clank = 1; }
      v += w * clank * 0.3f;
      clank *= 0.994f;
    }
    if (skid > 0.01f) {                        // визг покрышек
      lo += 0.12f * band;                      // шорох резины: шум в полосе около 850 Гц, без писка
      band += 0.12f * (w - lo - 0.6f * band);
      v += band * skid * 0.22f;
    }
    const int s = (int)(constrain(v, -1.0f, 1.0f) * (float)gain * 0.4f);
    for (int k = 0; k < 2; k++) blk[i * 2 + k] = constrain((int)blk[i * 2 + k] + s, -32768, 32767);
  }
}

static void gsEngine(bool tank, float rev, float skid) {
  audioBegin();
  gsTank = tank;
  gsRev = constrain(rev, 0.0f, 1.0f);
  gsSkid = constrain(skid, 0.0f, 1.0f);
  gsSeen = millis();
  audioExtraMix = gsEngineMix;
}
