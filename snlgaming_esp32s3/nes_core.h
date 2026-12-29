#pragma once
// ============================================================================
//  Компактное ядро NES / Dendy: 6502 + построчный PPU + APU (звук), тайминг NTSC.
//  Мапперы: 0 (NROM), 1 (MMC1), 2 (UxROM), 3 (CNROM), 4 (MMC3), 7 (AxROM),
//           11, 66 (GxROM), 71 (Camerica).
//  Не зависит от Arduino.
// ============================================================================
#include <stdint.h>
#include <string.h>
#if defined(__GNUC__)
#pragma GCC push_options
#pragma GCC optimize("O3")
#endif

typedef void (*NesLineFn)(int line, const uint8_t* px);   // 256 точек, значения 0..63

#define NES_SAMPLE_RATE 22050
#define NES_APU_BUF     512
#define NES_SMP_PER     ((uint32_t)(1789773ULL * 256 / NES_SAMPLE_RATE))

struct NesChan {
  uint8_t reg[4];
  uint8_t len, envDiv, envVol, linear, swDiv;
  bool envStart, linReload, swReload;
  uint16_t period, lfsr;
  uint32_t cnt;                                // такты CPU, 8 бит дробной части
  uint8_t pos;
};

struct Nes {
  // APU: 0,1 - прямоугольные, 2 - треугольный, 3 - шум; DMC отдельно
  NesChan ch[4];
  uint8_t apuOn, seqStep, seq5;
  int seqCyc;
  uint32_t smpAcc, smpPer;                     // smpPer - тактов CPU на отсчёт (x256), подстраивается под буфер
  int32_t hpIn, hpOut;
  uint8_t dmcReg[4], dmcLevel, dmcShift, dmcBits;
  uint16_t dmcAddr, dmcLeft;
  uint32_t dmcCnt;
  int16_t apuOut[NES_APU_BUF];
  int apuLen;
  // CPU
  uint16_t pc; uint8_t a, x, y, s, c, z, i, d, v, n;
  int stall, budget; bool nmi, irq;
  // PPU
  uint8_t ctrl, mask, status, oamAddr, readBuf, fineX, w, bus;
  uint16_t vaddr, taddr;
  // память
  uint8_t ram[0x800], vram[0x1000], pal[32], oam[256], prgRam[0x2000], chrRam[0x2000];
  uint8_t *prg, *chr; uint32_t prgSize, chrSize;
  uint8_t *prgMap[4], *chrMap[8], *nt[4];
  // картридж
  int mapper; bool chrIsRam, battery, ramDirty, fourScreen;
  uint8_t m1shift, m1count, m1reg[4];
  uint8_t m4sel, m4reg[8], m4latch, m4cnt; bool m4reload, m4irqOn;
  // джойстик: A,B,SELECT,START,UP,DOWN,LEFT,RIGHT (бит 0..7), 1 = нажата
  uint8_t pad, padShift, strobe;

  // ---------------------------------------------------------------- банки
  void prg8(int slot, int bank) {
    int n8 = prgSize >> 13; bank %= n8; if (bank < 0) bank += n8;
    prgMap[slot] = prg + bank * 0x2000;
  }
  void prg16(int slot, int bank) {
    int n16 = prgSize >> 14; bank %= n16; if (bank < 0) bank += n16;
    prg8(slot * 2, bank * 2); prg8(slot * 2 + 1, bank * 2 + 1);
  }
  void chr1(int slot, int bank) { chrMap[slot] = chr + (bank % (chrSize >> 10)) * 0x400; }
  void chr4(int slot, int bank) { for (int k = 0; k < 4; k++) chr1(slot * 4 + k, bank * 4 + k); }
  void chr8(int bank) { chr4(0, bank * 2); chr4(1, bank * 2 + 1); }
  void mirror(int m) {                        // 0 горизонт., 1 вертик., 2 экран A, 3 экран B
    static const uint8_t t[4][4] = {{0,0,1,1},{0,1,0,1},{0,0,0,0},{1,1,1,1}};
    for (int k = 0; k < 4; k++) nt[k] = vram + 0x400 * (fourScreen ? k : t[m][k]);
  }
  void mmc1Apply() {
    static const uint8_t mm[4] = {2, 3, 1, 0};
    mirror(mm[m1reg[0] & 3]);
    if (m1reg[0] & 0x10) { chr4(0, m1reg[1]); chr4(1, m1reg[2]); } else chr8(m1reg[1] >> 1);
    const int hi = prgSize > 0x40000 ? (m1reg[1] & 0x10) : 0;      // SUROM 512 КБ
    const int b = (m1reg[3] & 15) | hi, mode = (m1reg[0] >> 2) & 3;
    if (mode < 2) { prg16(0, b & ~1); prg16(1, b | 1); }
    else if (mode == 2) { prg16(0, hi); prg16(1, b); }
    else { prg16(0, b); prg16(1, prgSize > 0x40000 ? (hi | 15) : -1); }
  }
  void mmc3Apply() {
    const int cx = (m4sel & 0x80) ? 4 : 0;
    for (int k = 0; k < 2; k++) { chr1(cx + k * 2, m4reg[k] & ~1); chr1(cx + k * 2 + 1, m4reg[k] | 1); }
    for (int k = 0; k < 4; k++) chr1((cx ^ 4) + k, m4reg[2 + k]);
    const int sw = (m4sel & 0x40) ? 2 : 0;
    prg8(sw, m4reg[6] & 63); prg8(1, m4reg[7] & 63); prg8(sw ^ 2, -2); prg8(3, -1);
  }
  void mapperWrite(uint16_t a_, uint8_t val) {
    switch (mapper) {
      case 1:
        if (val & 0x80) { m1shift = m1count = 0; m1reg[0] |= 0x0C; mmc1Apply(); break; }
        m1shift |= (val & 1) << m1count;
        if (++m1count == 5) { m1reg[(a_ >> 13) & 3] = m1shift; m1shift = m1count = 0; mmc1Apply(); }
        break;
      case 2: prg16(0, val); break;
      case 3: chr8(val); break;
      case 4:
        switch (a_ & 0xE001) {
          case 0x8000: m4sel = val; mmc3Apply(); break;
          case 0x8001: m4reg[m4sel & 7] = val; mmc3Apply(); break;
          case 0xA000: mirror((val & 1) ? 0 : 1); break;
          case 0xC000: m4latch = val; break;
          case 0xC001: m4reload = true; break;
          case 0xE000: m4irqOn = false; irq = false; break;
          case 0xE001: m4irqOn = true; break;
        }
        break;
      case 7: prg16(0, (val & 7) * 2); prg16(1, (val & 7) * 2 + 1); mirror((val & 16) ? 3 : 2); break;
      case 11: prg16(0, (val & 3) * 2); prg16(1, (val & 3) * 2 + 1); chr8(val >> 4); break;
      case 66: prg16(0, ((val >> 4) & 3) * 2); prg16(1, ((val >> 4) & 3) * 2 + 1); chr8(val & 3); break;
      case 71: if (a_ >= 0xC000) prg16(0, val); break;
    }
  }
  void mmc3Clock() {
    if (mapper != 4 || !(mask & 0x18)) return;
    if (!m4cnt || m4reload) { m4cnt = m4latch; m4reload = false; } else m4cnt--;
    if (!m4cnt && m4irqOn) irq = true;
  }

  // ---------------------------------------------------------------- шина PPU
  uint8_t* ppuPtr(uint16_t a_) {
    a_ &= 0x3FFF;
    if (a_ < 0x2000) return chrMap[a_ >> 10] + (a_ & 0x3FF);
    return nt[(a_ >> 10) & 3] + (a_ & 0x3FF);
  }
  static int palIdx(uint16_t a_) { int k = a_ & 31; return (k & 0x13) == 0x10 ? k & 15 : k; }
  uint8_t ppuRead(uint16_t r) {
    if (r == 2) { bus = (status & 0xE0) | (bus & 31); status &= 0x7F; w = 0; }
    else if (r == 4) bus = oam[oamAddr];
    else if (r == 7) {
      const uint16_t a_ = vaddr & 0x3FFF;
      if (a_ >= 0x3F00) { bus = pal[palIdx(a_)]; readBuf = *ppuPtr(a_ - 0x1000); }
      else { bus = readBuf; readBuf = *ppuPtr(a_); }
      vaddr = (vaddr + ((ctrl & 4) ? 32 : 1)) & 0x7FFF;
    }
    return bus;
  }
  void ppuWrite(uint16_t r, uint8_t val) {
    bus = val;
    switch (r) {
      case 0:
        if (!(ctrl & 0x80) && (val & 0x80) && (status & 0x80)) nmi = true;
        ctrl = val; taddr = (taddr & ~0x0C00) | ((val & 3) << 10); break;
      case 1: mask = val; break;
      case 3: oamAddr = val; break;
      case 4: oam[oamAddr++] = val; break;
      case 5:
        if (!w) { fineX = val & 7; taddr = (taddr & ~31) | (val >> 3); }
        else taddr = (taddr & ~0x73E0) | ((val & 7) << 12) | ((val & 0xF8) << 2);
        w ^= 1; break;
      case 6:
        if (!w) taddr = (taddr & 0x00FF) | ((val & 0x3F) << 8);
        else { taddr = (taddr & 0x7F00) | val; vaddr = taddr; }
        w ^= 1; break;
      case 7: {
        const uint16_t a_ = vaddr & 0x3FFF;
        if (a_ >= 0x3F00) pal[palIdx(a_)] = val & 63;
        else if (a_ >= 0x2000 || chrIsRam) *ppuPtr(a_) = val;
        vaddr = (vaddr + ((ctrl & 4) ? 32 : 1)) & 0x7FFF;
      } break;
    }
  }

  // ---------------------------------------------------------------- APU
  void dmcRestart() { dmcAddr = 0xC000 + dmcReg[2] * 64; dmcLeft = dmcReg[3] * 16 + 1; }
  void apuWrite(uint16_t a_, uint8_t val) {
    static const uint8_t LT[32] = {10,254,20,2,40,4,80,6,160,8,60,10,14,12,26,14,12,16,24,18,48,20,96,22,192,24,72,26,16,28,32,30};
    if (a_ < 0x4010) {
      const int k = (a_ >> 2) & 3, r = a_ & 3;
      NesChan& q = ch[k];
      q.reg[r] = val;
      if (r == 1) q.swReload = true;
      if (r == 2 && k < 3) q.period = (q.period & 0x700) | val;
      if (r == 3) {
        if (k < 3) q.period = (q.period & 0xFF) | ((val & 7) << 8);
        if (apuOn & (1 << k)) q.len = LT[val >> 3];
        q.envStart = true; q.linReload = true;
        if (k < 2) q.pos = 0;
      }
    } else if (a_ < 0x4014) {
      dmcReg[a_ & 3] = val;
      if (a_ == 0x4011) dmcLevel = val & 127;
    } else if (a_ == 0x4015) {
      apuOn = val & 31;
      for (int k = 0; k < 4; k++) if (!(val & (1 << k))) ch[k].len = 0;
      if (!(val & 16)) dmcLeft = 0;
      else if (!dmcLeft) dmcRestart();
    } else if (a_ == 0x4017) {
      seq5 = val >> 7; seqStep = 0; seqCyc = 0;
      if (seq5) { quarterFrame(); halfFrame(); }
    }
  }
  void quarterFrame() {
    for (int k = 0; k < 4; k++) {
      NesChan& q = ch[k];
      if (k == 2) {
        if (q.linReload) q.linear = q.reg[0] & 127; else if (q.linear) q.linear--;
        if (!(q.reg[0] & 128)) q.linReload = false;
      } else if (q.envStart) {
        q.envStart = false; q.envVol = 15; q.envDiv = q.reg[0] & 15;
      } else if (q.envDiv) q.envDiv--;
      else {
        q.envDiv = q.reg[0] & 15;
        if (q.envVol) q.envVol--; else if (q.reg[0] & 32) q.envVol = 15;
      }
    }
  }
  int sweepTarget(int k) {
    const NesChan& q = ch[k];
    const int delta = q.period >> (q.reg[1] & 7);
    return (q.reg[1] & 8) ? q.period - delta - (k == 0) : q.period + delta;
  }
  void halfFrame() {
    for (int k = 0; k < 4; k++) {
      NesChan& q = ch[k];
      if (q.len && !(q.reg[0] & (k == 2 ? 128 : 32))) q.len--;
      if (k > 1) continue;
      const int to = sweepTarget(k);
      if (!q.swDiv && (q.reg[1] & 128) && (q.reg[1] & 7) && q.period >= 8 && to >= 0 && to <= 0x7FF) q.period = to;
      if (!q.swDiv || q.swReload) { q.swDiv = (q.reg[1] >> 4) & 7; q.swReload = false; }
      else q.swDiv--;
    }
  }
  int vol(const NesChan& q) { return (q.reg[0] & 16) ? (q.reg[0] & 15) : q.envVol; }
  void apuSample(uint32_t step_) {             // step_ - тактов CPU на отсчёт (x256)
    static const uint16_t NP[16] = {4,8,16,32,64,96,128,160,202,254,380,508,762,1016,2034,4068};
    static const uint16_t DP[16] = {428,380,340,320,286,254,226,214,190,160,142,128,106,84,72,54};
    static const uint8_t DUTY[4] = {0x02, 0x06, 0x1E, 0xF9};
    // 2 подотсчёта с усреднением: без этого прямоугольные волны «свистят» и хрипят (алиасинг)
    int acc = 0;
    const uint32_t sub_ = step_ / 2;
    uint32_t sp[2]; int sv[2]; uint8_t duty[2];
    for (int k = 0; k < 2; k++) {
      const NesChan& q = ch[k];
      sp[k] = (q.period + 1) * 512;
      sv[k] = (q.len && q.period >= 8 && sweepTarget(k) <= 0x7FF) ? 246 * vol(q) : 0;
      duty[k] = DUTY[q.reg[0] >> 6];
    }
    NesChan& t = ch[2];
    const uint32_t tp = (t.period + 1) * 256;
    const bool triRun = t.len && t.linear && t.period >= 2;
    NesChan& s_ = ch[3];
    const uint32_t np = NP[s_.reg[2] & 15] * 256;
    const int tap = (s_.reg[2] & 128) ? 6 : 1;
    const int nv = s_.len ? 162 * vol(s_) : 0;
    const uint32_t dp = DP[dmcReg[0] & 15] * 256;
    for (int o = 0; o < 2; o++) {
      const uint32_t st = o ? step_ - sub_ : sub_;
      int mix = 0;
      for (int k = 0; k < 2; k++) {
        NesChan& q = ch[k];
        q.cnt += st;
        while (q.cnt >= sp[k]) { q.cnt -= sp[k]; q.pos = (q.pos + 1) & 7; }
        if ((duty[k] >> q.pos) & 1) mix += sv[k];
      }
      t.cnt += st;
      while (t.cnt >= tp) { t.cnt -= tp; if (triRun) t.pos = (t.pos + 1) & 31; }
      mix += 279 * (t.pos < 16 ? 15 - t.pos : t.pos - 16);
      s_.cnt += st;
      while (s_.cnt >= np) {
        s_.cnt -= np;
        const int fb = (s_.lfsr ^ (s_.lfsr >> tap)) & 1;
        s_.lfsr = (s_.lfsr >> 1) | (fb << 14);
      }
      if (!(s_.lfsr & 1)) mix += nv;
      dmcCnt += st;
      while (dmcCnt >= dp) {
        dmcCnt -= dp;
        if (dmcBits) {
          if (dmcShift & 1) { if (dmcLevel <= 125) dmcLevel += 2; }
          else if (dmcLevel >= 2) dmcLevel -= 2;
          dmcShift >>= 1; dmcBits--;
        }
        if (!dmcBits && dmcLeft) {
          dmcShift = rd(dmcAddr); dmcBits = 8;
          dmcAddr = (dmcAddr + 1) | 0x8000;
          if (!--dmcLeft && (dmcReg[0] & 64)) dmcRestart();
        }
      }
      mix += 110 * dmcLevel;
      acc += mix;
    }
    const int mix = acc / 2;
    hpOut = mix - hpIn + hpOut - hpOut / 256;  // убираем постоянную составляющую
    hpIn = mix;
    if (apuLen < NES_APU_BUF) apuOut[apuLen++] = hpOut > 32767 ? 32767 : hpOut < -32768 ? -32768 : hpOut;
  }
  void apuRun(int cycles) {
    seqCyc += cycles;
    static const int AT[5] = {7457, 14913, 22371, 29829, 37281};
    const int last = seq5 ? 4 : 3;
    while (seqCyc >= AT[seqStep]) {
      const bool skip = seq5 && seqStep == 3;
      if (!skip) { quarterFrame(); if (seqStep == 1 || seqStep == last) halfFrame(); }
      if (seqStep == last) { seqCyc -= AT[last] + 1; seqStep = 0; } else seqStep++;
    }
    const uint32_t per = smpPer;
    smpAcc += cycles * 256;
    while (smpAcc >= per) { smpAcc -= per; apuSample(per); }
  }

  // ---------------------------------------------------------------- шина CPU
  uint8_t rd(uint16_t a_) {
    if (a_ >= 0x8000) return prgMap[(a_ >> 13) & 3][a_ & 0x1FFF];
    if (a_ < 0x2000) return ram[a_ & 0x7FF];
    if (a_ < 0x4000) return ppuRead(a_ & 7);
    if (a_ == 0x4016) {
      if (strobe) return 0x40 | (pad & 1);
      const uint8_t r = padShift & 1; padShift = (padShift >> 1) | 0x80; return 0x40 | r;
    }
    if (a_ >= 0x6000) return prgRam[a_ & 0x1FFF];
    if (a_ == 0x4015) return (ch[0].len ? 1 : 0) | (ch[1].len ? 2 : 0) | (ch[2].len ? 4 : 0) | (ch[3].len ? 8 : 0) | (dmcLeft ? 16 : 0);
    return a_ == 0x4017 ? 0x40 : 0;
  }
  void wr(uint16_t a_, uint8_t val) {
    if (a_ < 0x2000) ram[a_ & 0x7FF] = val;
    else if (a_ < 0x4000) ppuWrite(a_ & 7, val);
    else if (a_ >= 0x8000) mapperWrite(a_, val);
    else if (a_ >= 0x6000) { if (prgRam[a_ & 0x1FFF] != val) { prgRam[a_ & 0x1FFF] = val; ramDirty = true; } }
    else if (a_ == 0x4014) {
      for (int k = 0; k < 256; k++) oam[(uint8_t)(oamAddr + k)] = rd((val << 8) | k);
      stall += 513;
    } else if (a_ == 0x4016) { strobe = val & 1; if (strobe) padShift = pad; }
    else if (a_ < 0x4018) apuWrite(a_, val);
  }

  // ---------------------------------------------------------------- CPU 6502
  uint8_t imm8() { return rd(pc++); }
  uint16_t imm16() { uint16_t l = imm8(); return l | (imm8() << 8); }
  uint16_t zpw(uint8_t p) { return ram[p] | (ram[(uint8_t)(p + 1)] << 8); }
  void push(uint8_t val) { ram[0x100 + s--] = val; }
  uint8_t pop() { return ram[0x100 + ++s]; }
  uint8_t nz(uint8_t val) { z = !val; n = val >> 7; return val; }
  uint8_t flags() { return c | (z << 1) | (i << 2) | (d << 3) | 0x20 | (v << 6) | (n << 7); }
  void setFlags(uint8_t p) { c = p & 1; z = (p >> 1) & 1; i = (p >> 2) & 1; d = (p >> 3) & 1; v = (p >> 6) & 1; n = p >> 7; }
  void interrupt(uint16_t vec, uint8_t brk) {
    push(pc >> 8); push(pc); push(flags() | brk); i = 1; pc = rd(vec) | (rd(vec + 1) << 8);
  }
  void adc(uint8_t m) { const unsigned r = a + m + c; v = (~(a ^ m) & (a ^ r) & 0x80) != 0; c = r > 255; a = nz(r); }
  void cmp(uint8_t r, uint8_t m) { c = r >= m; nz(r - m); }
  uint8_t shift(int kind, uint8_t m) {        // 0 ASL, 1 ROL, 2 LSR, 3 ROR
    const uint8_t oc = c;
    if (kind < 2) { c = m >> 7; m = (m << 1) | (kind == 1 ? oc : 0); }
    else { c = m & 1; m = (m >> 1) | (kind == 3 ? oc << 7 : 0); }
    return nz(m);
  }
  void branch(bool take, int& cyc) {
    const int8_t off = imm8();
    if (take) { const uint16_t to = pc + off; cyc += 1 + ((to ^ pc) > 255); pc = to; }
  }
  // адрес операнда для групп cc=01 / cc=11; store - без штрафа за страницу
  uint16_t eaGroup(int mode, bool useY, bool store, int& cyc) {
    uint16_t base, e;
    switch (mode) {
      case 0: return zpw(imm8() + x);                                   // (zp,X)
      case 1: return imm8();                                            // zp
      case 2: return pc++;                                              // #imm
      case 3: return imm16();                                           // abs
      case 4: base = zpw(imm8()); e = base + y; break;                  // (zp),Y
      case 5: return (uint8_t)(imm8() + (useY ? y : x));                // zp,X
      case 6: base = imm16(); e = base + y; break;                      // abs,Y
      default: base = imm16(); e = base + (useY ? y : x); break;        // abs,X
    }
    if (!store && ((base ^ e) & 0xFF00)) cyc++;
    return e;
  }

  int step() {
    if (nmi) { nmi = false; interrupt(0xFFFA, 0); return 7; }
    if (irq && !i) { interrupt(0xFFFE, 0); return 7; }
    static const uint8_t CY[256] = {
      7,6,2,8,3,3,5,5,3,2,2,2,4,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,
      6,6,2,8,3,3,5,5,4,2,2,2,4,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,
      6,6,2,8,3,3,5,5,3,2,2,2,3,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,
      6,6,2,8,3,3,5,5,4,2,2,2,5,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,
      2,6,2,6,3,3,3,3,2,2,2,2,4,4,4,4, 2,6,2,6,4,4,4,4,2,5,2,5,5,5,5,5,
      2,6,2,6,3,3,3,3,2,2,2,2,4,4,4,4, 2,5,2,5,4,4,4,4,2,4,2,4,4,4,4,4,
      2,6,2,8,3,3,5,5,2,2,2,2,4,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,
      2,6,2,8,3,3,5,5,2,2,2,2,4,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7};
    const uint8_t op = imm8();
    int cyc = CY[op];
    uint16_t e; uint8_t m;
    switch (op) {
      case 0x00: pc++; interrupt(0xFFFE, 0x10); break;
      case 0x20: e = imm16(); pc--; push(pc >> 8); push(pc); pc = e; break;
      case 0x40: setFlags(pop()); e = pop(); pc = e | (pop() << 8); break;
      case 0x60: e = pop(); pc = (e | (pop() << 8)) + 1; break;
      case 0x4C: pc = imm16(); break;
      case 0x6C: e = imm16(); pc = rd(e) | (rd((e & 0xFF00) | ((e + 1) & 0xFF)) << 8); break;
      case 0x10: branch(!n, cyc); break;  case 0x30: branch(n, cyc); break;
      case 0x50: branch(!v, cyc); break;  case 0x70: branch(v, cyc); break;
      case 0x90: branch(!c, cyc); break;  case 0xB0: branch(c, cyc); break;
      case 0xD0: branch(!z, cyc); break;  case 0xF0: branch(z, cyc); break;
      case 0x08: push(flags() | 0x10); break;   case 0x28: setFlags(pop()); break;
      case 0x48: push(a); break;                case 0x68: a = nz(pop()); break;
      case 0x18: c = 0; break; case 0x38: c = 1; break; case 0x58: i = 0; break; case 0x78: i = 1; break;
      case 0xB8: v = 0; break; case 0xD8: d = 0; break; case 0xF8: d = 1; break;
      case 0x88: y = nz(y - 1); break; case 0xC8: y = nz(y + 1); break;
      case 0xCA: x = nz(x - 1); break; case 0xE8: x = nz(x + 1); break;
      case 0x8A: a = nz(x); break; case 0x98: a = nz(y); break; case 0xA8: y = nz(a); break;
      case 0xAA: x = nz(a); break; case 0x9A: s = x; break;     case 0xBA: x = nz(s); break;
      case 0x0A: case 0x2A: case 0x4A: case 0x6A: a = shift(op >> 5, a); break;
      case 0x24: case 0x2C:
        m = rd(op == 0x24 ? imm8() : imm16()); z = !(a & m); n = m >> 7; v = (m >> 6) & 1; break;
      case 0x84: ram[imm8()] = y; break;  case 0x94: ram[(uint8_t)(imm8() + x)] = y; break;
      case 0x8C: wr(imm16(), y); break;
      case 0x86: ram[imm8()] = x; break;  case 0x96: ram[(uint8_t)(imm8() + y)] = x; break;
      case 0x8E: wr(imm16(), x); break;
      case 0xA0: y = nz(imm8()); break;   case 0xA4: y = nz(ram[imm8()]); break;
      case 0xB4: y = nz(ram[(uint8_t)(imm8() + x)]); break;
      case 0xAC: y = nz(rd(imm16())); break;
      case 0xBC: y = nz(rd(eaGroup(7, false, false, cyc))); break;
      case 0xA2: x = nz(imm8()); break;   case 0xA6: x = nz(ram[imm8()]); break;
      case 0xB6: x = nz(ram[(uint8_t)(imm8() + y)]); break;
      case 0xAE: x = nz(rd(imm16())); break;
      case 0xBE: x = nz(rd(eaGroup(6, true, false, cyc))); break;
      case 0xC0: cmp(y, imm8()); break; case 0xC4: cmp(y, ram[imm8()]); break; case 0xCC: cmp(y, rd(imm16())); break;
      case 0xE0: cmp(x, imm8()); break; case 0xE4: cmp(x, ram[imm8()]); break; case 0xEC: cmp(x, rd(imm16())); break;
      default: {
        const int cc = op & 3, aaa = op >> 5, bbb = (op >> 2) & 7;
        if (cc == 1) {                                   // ORA AND EOR ADC STA LDA CMP SBC
          e = eaGroup(bbb, false, aaa == 4, cyc);
          if (aaa == 4) { if (bbb != 2) wr(e, a); break; }
          m = rd(e);
          switch (aaa) {
            case 0: a = nz(a | m); break; case 1: a = nz(a & m); break; case 2: a = nz(a ^ m); break;
            case 3: adc(m); break; case 5: a = nz(m); break; case 6: cmp(a, m); break; case 7: adc(~m); break;
          }
        } else if (cc == 2 && (bbb & 1)) {               // ASL ROL LSR ROR DEC INC по памяти
          if (aaa == 4 || aaa == 5) break;
          e = eaGroup(bbb, false, true, cyc);
          m = rd(e);
          if (mapper == 1 && e >= 0x8000) { wr(e, m); break; }
          wr(e, aaa < 4 ? shift(aaa, m) : nz(aaa == 6 ? m - 1 : m + 1));
        } else if (cc == 3 && op != 0x8B && op != 0xAB && op != 0x9B && op != 0x9F && op != 0x93 && op != 0xBB) {
          if (bbb == 2) {                                // неофиц. с #imm (минимум)
            m = imm8();
            if (op == 0xEB) adc(~m);
            else if (op == 0x0B || op == 0x2B) { a = nz(a & m); c = n; }
            else if (op == 0x4B) a = shift(2, a & m);
            break;
          }
          const bool useY = aaa == 4 || aaa == 5;        // SAX / LAX
          e = eaGroup(bbb, useY, aaa != 5, cyc);
          if (aaa == 4) { wr(e, a & x); break; }
          m = rd(e);
          if (aaa == 5) { a = x = nz(m); break; }
          m = aaa < 4 ? shift(aaa, m) : (uint8_t)(aaa == 6 ? m - 1 : m + 1);
          wr(e, m);
          switch (aaa) {                                 // SLO RLA SRE RRA DCP ISB
            case 0: a = nz(a | m); break; case 1: a = nz(a & m); break; case 2: a = nz(a ^ m); break;
            case 3: adc(m); break; case 6: cmp(a, m); break; case 7: adc(~m); break;
          }
        } else {                                         // NOP всех видов
          if (bbb == 3 || bbb == 7) pc += 2;
          else if (bbb == 1 || bbb == 5 || (bbb == 0 && (op & 0x9F) != 0x02)) pc++;
        }
      }
    }
    return cyc;
  }
  void run(int cycles) {
    budget += cycles;
    while (budget > 0) {
      if (stall) { const int k = stall < budget ? stall : budget; stall -= k; budget -= k; continue; }
      budget -= step();
    }
  }

  // ---------------------------------------------------------------- строка PPU
  // возвращает x, где случилось попадание спрайта 0 (или -1)
  int renderLine(int line, uint8_t* out) {
    uint8_t buf[256 + 16];
    int hit = -1;
    // на пропущенном кадре (out == nullptr) фон нужен только для попадания спрайта 0
    const unsigned row0 = (unsigned)(line - 1 - oam[0]);
    const bool needBg = out || (!(status & 0x40) && (mask & 0x10) && row0 < ((ctrl & 0x20) ? 16u : 8u));
    if (needBg) memset(buf, 0, sizeof(buf));
    if (needBg && (mask & 0x08)) {
      uint16_t va = vaddr;
      const int fy = va >> 12, tab = (ctrl & 0x10) ? 0x1000 : 0;
      static uint32_t SP[16];                    // 4 бита -> 4 байта (левая точка первой)
      static bool spReady = false;
      if (!spReady) {
        for (int k = 0; k < 16; k++) SP[k] = ((k >> 3) & 1) | (((k >> 2) & 1) << 8) | (((k >> 1) & 1) << 16) | ((uint32_t)(k & 1) << 24);
        spReady = true;
      }
      for (int t = 0; t < 33; t++) {
        const uint8_t* tbl = nt[(va >> 10) & 3];
        const int pa = tab + tbl[va & 0x3FF] * 16 + fy;
        const uint8_t* p = chrMap[pa >> 10] + (pa & 0x3FF);
        const uint8_t lo = p[0], hi = p[8];
        const uint8_t at = (tbl[0x3C0 | ((va >> 4) & 0x38) | ((va >> 2) & 7)] >> (((va >> 4) & 4) | (va & 2))) & 3;
        // по 4 точки за раз вместо одной (ESP32-S3 - little-endian)
        uint32_t q4[2] = { SP[lo >> 4] | (SP[hi >> 4] << 1), SP[lo & 15] | (SP[hi & 15] << 1) };
        for (int k = 0; k < 2; k++) q4[k] |= ((q4[k] | (q4[k] >> 1)) & 0x01010101u) * (uint32_t)(at << 2);
        memcpy(buf + t * 8, q4, 8);
        if ((va & 31) == 31) va = (va & ~31) ^ 0x400; else va++;
      }
    }
    uint8_t* bg = buf + fineX;
    if (needBg && !(mask & 0x02)) memset(bg, 0, 8);
    if (mask & 0x10) {
      uint8_t used[256] = {0};
      const int h = (ctrl & 0x20) ? 16 : 8;
      int count = 0;
      for (int k = 0; k < 64; k++) {
        const uint8_t* o = oam + k * 4;
        int row = line - 1 - o[0];
        if (row < 0 || row >= h) continue;
        if (++count > 8) { status |= 0x20; break; }
        if (!out && (k || !needBg)) continue;    // только считаем спрайты в строке
        if (o[2] & 0x80) row = h - 1 - row;
        int pa;
        if (h == 16) pa = ((o[1] & 1) << 12) + (o[1] & 0xFE) * 16 + (row & 7) + (row >= 8 ? 16 : 0);
        else pa = ((ctrl & 0x08) ? 0x1000 : 0) + o[1] * 16 + row;
        const uint8_t* p = chrMap[pa >> 10] + (pa & 0x3FF);
        for (int j = 0; j < 8; j++) {
          const int X = o[3] + j;
          if (X > 255 || (X < 8 && !(mask & 0x04))) continue;
          const int bit = (o[2] & 0x40) ? j : 7 - j;
          const uint8_t px = ((p[0] >> bit) & 1) | (((p[8] >> bit) & 1) << 1);
          if (!px || used[X]) continue;
          used[X] = 1;
          if (k == 0 && bg[X] && X < 255 && hit < 0) hit = X;
          if (!(o[2] & 0x20) || !(bg[X] & 3)) bg[X] = 0x10 | ((o[2] & 3) << 2) | px;
        }
      }
    }
    if (out) {
      const uint8_t gray = (mask & 1) ? 0x30 : 0x3F;
      uint8_t lp[32];                          // палитра строки считается один раз, а не на каждую точку
      for (int i = 0; i < 32; i++) lp[i] = pal[(i & 3) ? i : 0] & gray;
      for (int k = 0; k < 256; k++) out[k] = lp[bg[k]];
    }
    return hit;
  }

  // ---------------------------------------------------------------- кадр
  void frame(NesLineFn fn) {
    uint8_t px[256];
    static const int LEN[3] = {114, 114, 113};           // 341 точка PPU = 113.67 такта CPU
    for (int line = 0; line < 262; line++) {
      const int len = LEN[line % 3];
      int done = 0;
      if (line == 241) { status |= 0x80; run(1); done = 1; if (ctrl & 0x80) nmi = true; }
      if (line == 261) status &= 0x1F;
      if (line < 240) {
        const int hit = renderLine(line, fn ? px : nullptr);
        if (fn) fn(line, px);
        if (hit >= 0 && !(status & 0x40)) { done = hit / 3; run(done); status |= 0x40; }
      }
      if (done < 86) { run(86 - done); done = 86; }
      if ((line < 240 || line == 261) && (mask & 0x18)) {
        if ((vaddr & 0x7000) != 0x7000) vaddr += 0x1000;
        else {
          vaddr &= ~0x7000;
          int cy = (vaddr >> 5) & 31;
          if (cy == 29) { cy = 0; vaddr ^= 0x800; } else cy = (cy + 1) & 31;
          vaddr = (vaddr & ~0x3E0) | (cy << 5);
        }
        vaddr = (vaddr & ~0x41F) | (taddr & 0x41F);
        if (line == 261) vaddr = taddr;
        mmc3Clock();
      }
      run(len - done);
      apuRun(len);
    }
  }

  // ---------------------------------------------------------------- загрузка iNES
  // rom должен жить, пока идёт игра. false: не iNES или неизвестный маппер.
  bool load(uint8_t* rom, uint32_t size) {
    memset(this, 0, sizeof(*this));
    if (size < 16 || memcmp(rom, "NES\x1a", 4)) return false;
    prgSize = rom[4] * 0x4000u; chrSize = rom[5] * 0x2000u;
    const uint32_t off = 16 + ((rom[6] & 4) ? 512 : 0);
    if (!prgSize || off + prgSize + chrSize > size) return false;
    // старые дампы с мусором в байтах 7..15 («DiskDude!»): старшую часть маппера не берём
    const bool dirty = rom[12] | rom[13] | rom[14] | rom[15];
    mapper = (rom[6] >> 4) | (dirty ? 0 : (rom[7] & 0xF0));
    if (!(mapper <= 4 || mapper == 7 || mapper == 11 || mapper == 66 || mapper == 71)) return false;
    battery = rom[6] & 2; fourScreen = rom[6] & 8;
    prg = rom + off;
    chrIsRam = !chrSize;
    if (chrIsRam) { chr = chrRam; chrSize = sizeof(chrRam); } else chr = prg + prgSize;
    mirror((rom[6] & 1) ? 1 : 0);
    prg16(0, 0); prg16(1, -1); chr8(0);
    if (mapper == 1) { m1reg[0] = 0x0C; m1reg[2] = 1; mmc1Apply(); }
    if (mapper == 4) { static const uint8_t init[8] = {0, 2, 4, 5, 6, 7, 0, 1}; memcpy(m4reg, init, 8); mmc3Apply(); }
    if (mapper == 7 || mapper == 11 || mapper == 66) { prg16(0, 0); prg16(1, 1); }
    s = 0xFD; i = 1;
    smpPer = NES_SMP_PER;
    ch[3].lfsr = 1;
    pc = rd(0xFFFC) | (rd(0xFFFD) << 8);
    return true;
  }
};
#if defined(__GNUC__)
#pragma GCC pop_options
#endif
