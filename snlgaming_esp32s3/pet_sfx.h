#pragma once
// Звуки питомца: губка, душ, лапа по клубку, писк мыши.
// Всё синтезируется платой в PSRAM, файлы на SD не нужны. Подключать ПОСЛЕ audio_engine.h.
#define PS_RATE  22050
#define PS_VOICE 2
enum { PS_SCRUB, PS_WATER, PS_PAW, PS_SQUEAK, PS_N };
static int16_t* psClip[PS_N];
static uint32_t psLen[PS_N];

static float psNoise() {
  static uint32_t r = 0x2545F491;
  r ^= r << 13; r ^= r >> 17; r ^= r << 5;
  return (int32_t)r / 2147483648.0f;
}

static void psMake(int id) {
  static const float dur[PS_N] = { 0.8f, 1.5f, 0.16f, 0.22f };
  const uint32_t n = (uint32_t)(dur[id] * PS_RATE);
  int16_t* d = (int16_t*)ps_malloc(n * 2);
  if (!d) return;
  float lp = 0, lp2 = 0, ph = 0, bub = 0, bubF = 0, bubPh = 0;
  for (uint32_t i = 0; i < n; i++) {
    const float t = (float)i / PS_RATE, w = psNoise();
    float v = 0;
    lp  += (w - lp) * 0.25f;
    lp2 += (w - lp2) * 0.04f;
    switch (id) {
      case PS_SCRUB: {                     // губка туда-сюда и лопающиеся пузырьки
        const float s = fabsf(sinf(3.1416f * t / 0.2f));
        v = (lp - lp2) * s * s * 0.9f;
        if (psNoise() > 0.9994f) { bub = 1; bubF = 900 + 1400 * fabsf(psNoise()); bubPh = 0; }
        break;
      }
      case PS_WATER:                       // душ: шипение струй и капли
        v = (w - lp) * 0.18f + (lp - lp2) * 0.45f;
        if (psNoise() > 0.998f) { bub = 0.7f; bubF = 600 + 1200 * fabsf(psNoise()); bubPh = 0; }
        break;
      case PS_PAW:                         // мягкий удар лапой
        v = lp2 * 4.0f * expf(-t * 40) + sinf(6.2832f * 130 * t) * 0.7f * expf(-t * 30);
        break;
      default:                             // писк мыши: два коротких
        ph += (3200 + 900 * sinf(t * 90)) / PS_RATE; if (ph >= 1) ph -= 1;
        v = sinf(ph * 6.2832f) * 0.5f * (t < 0.08f ? sinf(3.1416f * t / 0.08f) : (t > 0.12f ? sinf(3.1416f * (t - 0.12f) / 0.1f) : 0));
        break;
    }
    if (bub > 0.01f) {                     // пузырёк/капля: тон, уходящий вверх
      bubPh += bubF / PS_RATE; bubF *= 1.0015f;
      v += sinf(bubPh * 6.2832f) * bub * 0.35f;
      bub *= 0.992f;
    }
    d[i] = (int16_t)(constrain(v, -1.0f, 1.0f) * 28000);
  }
  psClip[id] = d; psLen[id] = n;
}

// loop = true: звучит, пока вызывают каждый кадр, и сам смолкает.
static void psPlay(int id, bool loop = false) {
  audioBegin();
  if (!psClip[id]) psMake(id);
  if (psClip[id]) sfxClipPlay(PS_VOICE, psClip[id], psLen[id], PS_RATE, loop);
}
