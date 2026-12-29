#pragma once
// Звуки FREERIDE, считаются на лету (файлы на SD не нужны):
// ветер, шорох покрышек, трещотка втулки, прыжок, приземление, падение, трюк.
static volatile float frsSpeed = 0;          // 0..1
static volatile bool  frsAir = false, frsDown = false;
static volatile uint8_t frsJump = 0, frsLand = 0, frsCrash = 0, frsTrick = 0;   // счётчики событий

static void frsMix(int16_t* blk, uint32_t gain) {
  static uint32_t rnd = 0x1234567;
  static float lp1 = 0, lp2 = 0, wind = 0, click = 0, clickT = 0, thud = 0, thudPh = 0, crash = 0, whoosh = 0, ding = 0, dingPh = 0, spd = 0;
  static uint8_t jump = 0, land = 0, hit = 0, trick = 0;
  const float dt = 1.0f / AUDIO_SAMPLE_RATE;
  if (jump != frsJump)   { jump = frsJump;   whoosh = 1; }
  if (land != frsLand)   { land = frsLand;   thud = 1; thudPh = 0; }
  if (hit != frsCrash)   { hit = frsCrash;   crash = 1; thud = 1; thudPh = 0; }
  if (trick != frsTrick) { trick = frsTrick; ding = 1; dingPh = 0; }
  const bool air = frsAir, down = frsDown;

  for (int i = 0; i < AUDIO_BLOCK_FRAMES; i++) {
    spd += (frsSpeed - spd) * 0.0005f;        // без щелчков при смене скорости
    rnd ^= rnd << 13; rnd ^= rnd >> 17; rnd ^= rnd << 5;
    const float n = (int32_t)rnd / 2147483648.0f;
    lp1 += (n - lp1) * (0.03f + 0.12f * spd); // ветер: выше скорость - ярче
    lp2 += (n - lp2) * 0.015f;                // гул покрышек
    wind += ((air ? 1.3f : 1.0f) - wind) * 0.0004f;

    float v = lp1 * spd * spd * 0.55f * wind;
    if (!air && !down) v += (lp2 * 1.6f + (fabsf(n) > 0.985f ? n * 0.25f : 0)) * spd * 0.6f;   // грунт и камешки

    if (!down && spd > 0.05f) {               // трещотка: чем быстрее, тем чаще
      clickT += dt * (10.0f + 45.0f * spd);
      if (clickT >= 1) { clickT -= 1; click = 1; }
    }
    v += (n * 0.5f + 0.5f) * click * (air ? 0.45f : 0.18f);
    click *= 0.965f;

    v += n * whoosh * whoosh * 0.25f;  whoosh *= 0.9997f;
    if (thud > 0.001f) {                      // глухой удар с понижением тона
      thudPh += dt * (60.0f + 120.0f * thud);
      v += (sinf(thudPh * 6.2832f) * 0.8f + lp1 * 0.6f) * thud;
      thud *= 0.9995f;
    }
    v += (n * 0.5f + lp1) * crash * (0.6f + 0.4f * sinf(crash * 60.0f));  crash *= 0.99988f;   // треск падения
    if (ding > 0.001f) {                      // две ноты за трюк
      dingPh += dt * (ding > 0.5f ? 880.0f : 1320.0f);
      v += sinf(dingPh * 6.2832f) * 0.3f * (ding > 0.5f ? ding : ding * 2);
      ding *= 0.9998f;
    }

    const int s = (int)(constrain(v, -1.0f, 1.0f) * (float)gain * 0.55f);
    for (int k = 0; k < 2; k++) blk[i * 2 + k] = constrain((int)blk[i * 2 + k] + s, -32768, 32767);
  }
}

static void frsStart() {
  audioBegin();
  frsSpeed = 0; frsAir = frsDown = false;
  audioExtraMix = frsMix;
}
static void frsStop() { if (audioExtraMix == frsMix) audioExtraMix = nullptr; }

// раз в кадр: состояние заезда -> звук
static void frsUpdate(const FrGame& g) {
  static bool air = false, crashed = false;
  static float popupT = 0;
  if (audioExtraMix != frsMix) audioExtraMix = frsMix;      // после паузы
  frsSpeed = constrain(g.v / 18.0f, 0.0f, 1.0f);
  frsAir = g.air; frsDown = g.crashed;
  if (g.crashed && !crashed) frsCrash++;
  else if (g.air && !air) frsJump++;
  else if (!g.air && air && !g.crashed) frsLand++;
  if (g.popupT > popupT && g.popupVal > 0) frsTrick++;
  air = g.air; crashed = g.crashed; popupT = g.popupT;
}
