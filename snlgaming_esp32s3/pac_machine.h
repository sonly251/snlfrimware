#pragma once
// Аппаратная часть автомата Pac-Man: память, порты, видео, звук WSG. Не зависит от Arduino.
// Карта памяти и положение спрайтов - по проекту Galagino (Till Harbaum, GPL-3.0).
#include <stdint.h>
#include <string.h>
#include "pac_z80.h"

struct PacMachine {
  uint8_t rom[0x4000], ram[0x1000];
  uint8_t gfxTile[0x1000], gfxSpr[0x1000], promPal[32], promLut[256], promWave[256];
  uint8_t coord[16], snd[32];
  uint8_t screen[288 * 224];                 // номера цветов палитры
  uint8_t tiles[256][64], sprites[64][256];
  uint8_t in0, in1, vec;
  bool irqOn, sndOn;
  PacZ80 cpu;
};
static PacMachine* pacM = nullptr;

static uint8_t pacRd(uint16_t ad) {
  ad &= 0x7FFF;
  if (ad < 0x4000) return pacM->rom[ad];
  if ((ad & 0xF000) == 0x4000) return pacM->ram[ad & 0x0FFF];
  switch (ad & 0xF0C0) {
    case 0x5000: return pacM->in0;
    case 0x5040: return pacM->in1;
    case 0x5080: return 0xC9;                // DIP: 1 монета, 3 жизни, бонус 10000, обычная сложность
  }
  return 0xFF;
}
static void pacWr(uint16_t ad, uint8_t v) {
  ad &= 0x7FFF;
  if ((ad & 0xF000) == 0x4000) { pacM->ram[ad & 0x0FFF] = v; return; }
  if ((ad & 0xFF00) != 0x5000) return;
  const uint8_t lo = ad & 0xFF;
  if (lo == 0x00) pacM->irqOn = v & 1;
  else if (lo == 0x01) pacM->sndOn = v & 1;
  else if (lo >= 0x40 && lo < 0x60) pacM->snd[lo - 0x40] = v & 15;
  else if (lo >= 0x60 && lo < 0x70) pacM->coord[lo - 0x60] = v;
}
static void pacOut(uint8_t, uint8_t v) { pacM->vec = v; }

// вызывается после загрузки всех ROM
static void pacReset() {
  PacMachine& m = *pacM;
  for (int n = 0; n < 256; n++)
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
      const uint8_t v = m.gfxTile[n * 16 + 15 - x - 2 * (y & 4)];
      m.tiles[n][y * 8 + x] = ((v & (0x08 >> (y & 3))) ? 1 : 0) | ((v & (0x80 >> (y & 3))) ? 2 : 0);
    }
  for (int n = 0; n < 64; n++)
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
      const int sy = (y + 4) & 15;
      const int idx = ((sy & 8) << 1) + (((x & 8) ^ 8) << 2) + (7 - (x & 7)) + 2 * (sy & 4);
      const uint8_t v = m.gfxSpr[n * 64 + idx];
      m.sprites[n][y * 16 + x] = ((v & (0x08 >> (sy & 3))) ? 1 : 0) | ((v & (0x80 >> (sy & 3))) ? 2 : 0);
    }
  memset(m.ram, 0, sizeof(m.ram)); memset(m.coord, 0, sizeof(m.coord)); memset(m.snd, 0, sizeof(m.snd));
  m.in0 = m.in1 = 0xFF; m.vec = 0; m.irqOn = m.sndOn = false;
  m.cpu.rd = pacRd; m.cpu.wr = pacWr; m.cpu.out = pacOut; m.cpu.reset();
}

// один кадр (1/60.6 с): 3.072 МГц это примерно 5300 инструкций
static void pacRunFrame() {
  for (int i = 0; i < 5300; i++) pacM->cpu.step();
  if (pacM->irqOn) pacM->cpu.irq(pacM->vec);
}

static int pacTileAddr(int row, int col) {
  if (row < 2)   return 0x3C0 + row * 32 + 29 - col;
  if (row >= 34) return (row - 34) * 32 + 29 - col;
  return 928 - 32 * col + (row - 2);
}

static void pacRender() {
  PacMachine& m = *pacM;
  for (int row = 0; row < 36; row++) for (int col = 0; col < 28; col++) {
    const int ad = pacTileAddr(row, col);
    const uint8_t* t = m.tiles[m.ram[ad]];
    const uint8_t* lut = &m.promLut[(m.ram[0x400 + ad] & 63) * 4];
    uint8_t* d = &m.screen[row * 8 * 224 + col * 8];
    for (int y = 0; y < 8; y++, d += 224) for (int x = 0; x < 8; x++) d[x] = lut[*t++] & 15;
  }
  for (int s = 7; s >= 0; s--) {             // спрайт 0 поверх остальных
    const uint8_t a0 = m.ram[0x0FF0 + s * 2], col = m.ram[0x0FF1 + s * 2] & 63;
    const int sx = 239 - m.coord[s * 2], sy = 272 - m.coord[s * 2 + 1];
    const uint8_t* g = m.sprites[a0 >> 2];
    for (int y = 0; y < 16; y++) {
      const int py = sy + y;
      if (py < 16 || py >= 272) continue;
      for (int x = 0; x < 16; x++) {
        const int px = sx + x;
        if (px < 0 || px >= 224) continue;
        const uint8_t v = g[((a0 & 1) ? 15 - y : y) * 16 + ((a0 & 2) ? 15 - x : x)];
        const uint8_t c = m.promLut[col * 4 + v] & 15;
        if (c) m.screen[py * 224 + px] = c;
      }
    }
  }
}

static void pacColor(int n, int* r, int* g, int* b) {
  const uint8_t v = pacM->promPal[n & 31];
  *r = ((v >> 0) & 1) * 0x21 + ((v >> 1) & 1) * 0x47 + ((v >> 2) & 1) * 0x97;
  *g = ((v >> 3) & 1) * 0x21 + ((v >> 4) & 1) * 0x47 + ((v >> 5) & 1) * 0x97;
  *b = ((v >> 6) & 1) * 0x51 + ((v >> 7) & 1) * 0xAE;
}

// WSG: 3 голоса, 96 кГц, волна 32 отсчёта из 82s126.1m. Подмешивает в стерео-блок.
static void pacSound(int16_t* blk, int frames, uint32_t rate, uint32_t gainQ15) {
  static uint32_t acc[3];
  PacMachine& m = *pacM;
  if (!m.sndOn) return;
  uint32_t step[3]; int vol[3]; const uint8_t* wave[3];
  for (int ch = 0; ch < 3; ch++) {
    const uint8_t* s = &m.snd[ch * 5];
    uint32_t fr = ch == 0 ? s[0x10] : 0;
    fr |= (s[0x11] << 4) | (s[0x12] << 8) | (s[0x13] << 12) | (s[0x14] << 16);
    step[ch] = (uint32_t)((uint64_t)fr * 96000 / rate);
    vol[ch] = s[0x15];
    wave[ch] = &m.promWave[(s[0x05] & 7) * 32];
  }
  for (int i = 0; i < frames; i++) {
    int v = 0;
    for (int ch = 0; ch < 3; ch++) {
      v += vol[ch] * ((wave[ch][(acc[ch] >> 15) & 31] & 15) - 7);
      acc[ch] += step[ch];
    }
    v = (int)(((int64_t)v * 64 * gainQ15) >> 15);
    for (int k = 0; k < 2; k++) {
      int o = blk[i * 2 + k] + v;
      blk[i * 2 + k] = o > 32767 ? 32767 : o < -32768 ? -32768 : o;
    }
  }
}
