#pragma once
// Компактный интерпретатор Z80. Память и порты даёт хост: rd(), wr(), out().
#include <stdint.h>

struct PacZ80 {
  uint8_t a, f, b, c, d, e, h, l, a2, f2, b2, c2, d2, e2, h2, l2, i, r, im;
  uint16_t pc, sp, ix, iy;
  bool iff1, iff2, halted, eiWait;
  uint8_t (*rd)(uint16_t);
  void (*wr)(uint16_t, uint8_t);
  void (*out)(uint8_t, uint8_t);
  enum { CF = 1, NF = 2, PF = 4, XF = 8, HF = 16, YF = 32, ZF = 64, SF = 128 };

  void reset() {
    a = f = 0xFF; b = c = d = e = h = l = a2 = f2 = b2 = c2 = d2 = e2 = h2 = l2 = i = r = im = 0;
    pc = 0; sp = 0xFFFF; ix = iy = 0xFFFF; iff1 = iff2 = halted = eiWait = false;
  }
  uint8_t fetch() { return rd(pc++); }
  uint16_t fetch16() { uint8_t lo = fetch(); return lo | (fetch() << 8); }
  uint16_t rd16(uint16_t ad) { uint8_t lo = rd(ad); return lo | (rd((uint16_t)(ad + 1)) << 8); }
  void wr16(uint16_t ad, uint16_t v) { wr(ad, v & 255); wr((uint16_t)(ad + 1), v >> 8); }
  void push(uint16_t v) { wr(--sp, v >> 8); wr(--sp, v & 255); }
  uint16_t pop() { uint16_t v = rd16(sp); sp += 2; return v; }
  uint16_t BC() { return (b << 8) | c; }
  uint16_t DE() { return (d << 8) | e; }
  uint16_t HL() { return (h << 8) | l; }
  void setBC(uint16_t v) { b = v >> 8; c = v; }
  void setDE(uint16_t v) { d = v >> 8; e = v; }
  void setHL(uint16_t v) { h = v >> 8; l = v; }

  static uint8_t par(uint8_t v) { return __builtin_parity(v) ? 0 : PF; }
  static uint8_t sz(uint8_t v) { return (v & (SF | YF | XF)) | (v ? 0 : ZF); }
  static uint8_t szp(uint8_t v) { return sz(v) | par(v); }

  uint8_t add8(uint8_t x, uint8_t y, int cy) {
    int res = x + y + cy; uint8_t v = res;
    f = sz(v) | ((x ^ y ^ v) & HF) | ((~(x ^ y) & (x ^ v) & 0x80) ? PF : 0) | (res > 255 ? CF : 0);
    return v;
  }
  uint8_t sub8(uint8_t x, uint8_t y, int cy) {
    int res = x - y - cy; uint8_t v = res;
    f = sz(v) | NF | ((x ^ y ^ v) & HF) | (((x ^ y) & (x ^ v) & 0x80) ? PF : 0) | (res < 0 ? CF : 0);
    return v;
  }
  void alu(int op, uint8_t v) {
    switch (op) {
      case 0: a = add8(a, v, 0); break;
      case 1: a = add8(a, v, f & CF); break;
      case 2: a = sub8(a, v, 0); break;
      case 3: a = sub8(a, v, f & CF); break;
      case 4: a &= v; f = szp(a) | HF; break;
      case 5: a ^= v; f = szp(a); break;
      case 6: a |= v; f = szp(a); break;
      default: sub8(a, v, 0); f = (f & ~(XF | YF)) | (v & (XF | YF)); break;
    }
  }
  uint8_t inc8(uint8_t v) { v++; f = (f & CF) | sz(v) | ((v & 15) ? 0 : HF) | (v == 0x80 ? PF : 0); return v; }
  uint8_t dec8(uint8_t v) { v--; f = (f & CF) | NF | sz(v) | ((v & 15) == 15 ? HF : 0) | (v == 0x7F ? PF : 0); return v; }
  uint16_t add16(uint16_t x, uint16_t y) {
    uint32_t res = x + y;
    f = (f & (SF | ZF | PF)) | (((x ^ y ^ res) >> 8) & HF) | ((res >> 8) & (XF | YF)) | (res > 0xFFFF ? CF : 0);
    return res;
  }
  void adc16(uint16_t y, bool sub) {
    uint16_t x = HL(); int cy = f & CF;
    int32_t res = sub ? (int32_t)x - y - cy : (int32_t)x + y + cy;
    uint16_t v = res;
    bool ov = sub ? ((x ^ y) & (x ^ v) & 0x8000) : (~(x ^ y) & (x ^ v) & 0x8000);
    f = ((v >> 8) & (SF | YF | XF)) | (v ? 0 : ZF) | (((x ^ y ^ v) >> 8) & HF) | (ov ? PF : 0) |
        (sub ? NF : 0) | ((res < 0 || res > 0xFFFF) ? CF : 0);
    setHL(v);
  }
  uint8_t rot(int op, uint8_t v) {
    uint8_t cy = 0, res = 0;
    switch (op) {
      case 0: cy = v >> 7; res = (v << 1) | cy; break;
      case 1: cy = v & 1;  res = (v >> 1) | (cy << 7); break;
      case 2: cy = v >> 7; res = (v << 1) | (f & CF); break;
      case 3: cy = v & 1;  res = (v >> 1) | ((f & CF) << 7); break;
      case 4: cy = v >> 7; res = v << 1; break;
      case 5: cy = v & 1;  res = (v >> 1) | (v & 0x80); break;
      case 6: cy = v >> 7; res = (v << 1) | 1; break;
      default: cy = v & 1; res = v >> 1; break;
    }
    f = szp(res) | cy;
    return res;
  }
  bool cond(int y) {
    static const uint8_t m[4] = { ZF, CF, PF, SF };
    return ((f & m[y >> 1]) != 0) == (bool)(y & 1);
  }
  // регистры по номеру; 4/5 при префиксе DD/FD - половинки IX/IY
  uint8_t getR(int n, uint16_t* x) {
    switch (n) {
      case 0: return b; case 1: return c; case 2: return d; case 3: return e;
      case 4: return x ? *x >> 8 : h; case 5: return x ? *x & 255 : l;
      default: return a;
    }
  }
  void setR(int n, uint8_t v, uint16_t* x) {
    switch (n) {
      case 0: b = v; break; case 1: c = v; break; case 2: d = v; break; case 3: e = v; break;
      case 4: if (x) *x = (*x & 0x00FF) | (v << 8); else h = v; break;
      case 5: if (x) *x = (*x & 0xFF00) | v; else l = v; break;
      default: a = v; break;
    }
  }
  uint16_t memAddr(uint16_t* x) { if (!x) return HL(); int8_t o = (int8_t)fetch(); return *x + o; }
  uint16_t getRP(int p, uint16_t* x) { return p == 0 ? BC() : p == 1 ? DE() : p == 2 ? (x ? *x : HL()) : sp; }
  void setRP(int p, uint16_t v, uint16_t* x) {
    if (p == 0) setBC(v); else if (p == 1) setDE(v); else if (p == 3) sp = v; else if (x) *x = v; else setHL(v);
  }

  void irq(uint8_t vec) {
    if (!iff1 || eiWait) return;
    halted = false; iff1 = iff2 = false; push(pc);
    pc = (im == 2) ? rd16((uint16_t)((i << 8) | vec)) : 0x38;
  }

  void step() {
    eiWait = false;
    if (halted) return;
    uint16_t* x = nullptr;
    uint8_t op = fetch(); r = (r & 0x80) | ((r + 1) & 0x7F);
    while (op == 0xDD || op == 0xFD) { x = op == 0xDD ? &ix : &iy; op = fetch(); }
    if (op == 0xCB) { cb(x); return; }
    if (op == 0xED) { ed(); return; }
    const int q1 = op >> 6, y = (op >> 3) & 7, z = op & 7, p = y >> 1, q = y & 1;

    if (q1 == 1) {                                   // LD r,r
      if (op == 0x76) { halted = true; return; }
      if (z == 6)      { uint8_t v = rd(memAddr(x)); setR(y, v, nullptr); }
      else if (y == 6) { uint16_t ad = memAddr(x); wr(ad, getR(z, nullptr)); }
      else setR(y, getR(z, x), x);
      return;
    }
    if (q1 == 2) { alu(y, z == 6 ? rd(memAddr(x)) : getR(z, x)); return; }

    if (q1 == 0) {
      switch (z) {
        case 0:
          if (y == 1) { uint8_t t = a; a = a2; a2 = t; t = f; f = f2; f2 = t; }
          else if (y >= 2) {
            int8_t o = (int8_t)fetch();
            bool go = y == 3 || (y == 2 ? (--b != 0) : cond(y - 4));
            if (go) pc += o;
          }
          break;
        case 1:
          if (!q) setRP(p, fetch16(), x);
          else { uint16_t res = add16(getRP(2, x), getRP(p, x)); setRP(2, res, x); }
          break;
        case 2:
          if (p < 2) { uint16_t ad = p ? DE() : BC(); if (q) a = rd(ad); else wr(ad, a); }
          else {
            uint16_t ad = fetch16();
            if (p == 2) { if (q) setRP(2, rd16(ad), x); else wr16(ad, getRP(2, x)); }
            else        { if (q) a = rd(ad); else wr(ad, a); }
          }
          break;
        case 3: setRP(p, getRP(p, x) + (q ? -1 : 1), x); break;
        case 4: case 5:
          if (y == 6) { uint16_t ad = memAddr(x); uint8_t v = rd(ad); wr(ad, z == 4 ? inc8(v) : dec8(v)); }
          else { uint8_t v = getR(y, x); setR(y, z == 4 ? inc8(v) : dec8(v), x); }
          break;
        case 6:
          if (y == 6) { uint16_t ad = memAddr(x); wr(ad, fetch()); }
          else setR(y, fetch(), x);
          break;
        default: {
          const uint8_t keep = f & (SF | ZF | PF);
          uint8_t cy;
          switch (y) {
            case 0: cy = a >> 7; a = (a << 1) | cy; break;
            case 1: cy = a & 1;  a = (a >> 1) | (cy << 7); break;
            case 2: cy = a >> 7; a = (a << 1) | (f & CF); break;
            case 3: cy = a & 1;  a = (a >> 1) | ((f & CF) << 7); break;
            case 4: {                                 // DAA
              uint8_t fix = 0; cy = f & CF;
              if ((f & HF) || (a & 15) > 9) fix = 6;
              if (cy || a > 0x99) { fix |= 0x60; cy = 1; }
              const uint8_t v = (f & NF) ? a - fix : a + fix;
              f = szp(v) | ((a ^ v) & HF) | (f & NF) | cy; a = v;
              return;
            }
            case 5: a = ~a; f = (f & (SF | ZF | PF | CF)) | HF | NF | (a & (XF | YF)); return;
            case 6: f = keep | CF | (a & (XF | YF)); return;
            default: f = keep | ((f & CF) ? HF : CF) | (a & (XF | YF)); return;
          }
          f = keep | cy | (a & (XF | YF));
        }
      }
      return;
    }

    switch (z) {                                      // q1 == 3
      case 0: if (cond(y)) pc = pop(); break;
      case 1:
        if (!q) { uint16_t v = pop(); if (p == 3) { a = v >> 8; f = v; } else setRP(p, v, x); }
        else if (p == 0) pc = pop();
        else if (p == 1) {
          uint8_t t;
          t = b; b = b2; b2 = t; t = c; c = c2; c2 = t; t = d; d = d2; d2 = t;
          t = e; e = e2; e2 = t; t = h; h = h2; h2 = t; t = l; l = l2; l2 = t;
        }
        else if (p == 2) pc = getRP(2, x);
        else sp = getRP(2, x);
        break;
      case 2: { uint16_t ad = fetch16(); if (cond(y)) pc = ad; break; }
      case 3:
        if (y == 0) pc = fetch16();
        else if (y == 2) out(fetch(), a);
        else if (y == 3) { fetch(); a = 0xFF; }
        else if (y == 4) { uint16_t v = rd16(sp); wr16(sp, getRP(2, x)); setRP(2, v, x); }
        else if (y == 5) { uint16_t t = DE(); setDE(HL()); setHL(t); }
        else if (y == 6) iff1 = iff2 = false;
        else if (y == 7) { iff1 = iff2 = true; eiWait = true; }
        break;
      case 4: { uint16_t ad = fetch16(); if (cond(y)) { push(pc); pc = ad; } break; }
      case 5:
        if (!q) push(p == 3 ? (uint16_t)((a << 8) | f) : getRP(p, x));
        else if (p == 0) { uint16_t ad = fetch16(); push(pc); pc = ad; }
        break;
      case 6: alu(y, fetch()); break;
      default: push(pc); pc = y * 8; break;
    }
  }

  void cb(uint16_t* x) {
    uint16_t ad = 0;
    if (x) { int8_t o = (int8_t)fetch(); ad = *x + o; }
    const uint8_t op = fetch();
    const int g = op >> 6, y = (op >> 3) & 7, z = op & 7;
    const bool mem = x || z == 6;
    if (!x && z == 6) ad = HL();
    uint8_t v = mem ? rd(ad) : getR(z, nullptr);
    if (g == 1) {
      const uint8_t tb = v & (1 << y);
      f = (f & CF) | HF | (tb ? (tb & SF) : (ZF | PF)) | (v & (XF | YF));
      return;
    }
    v = g == 0 ? rot(y, v) : g == 2 ? (uint8_t)(v & ~(1 << y)) : (uint8_t)(v | (1 << y));
    if (mem) wr(ad, v);
    if (z != 6) setR(z, v, nullptr);
  }

  void ed() {
    const uint8_t op = fetch();
    const int g = op >> 6, y = (op >> 3) & 7, z = op & 7, p = y >> 1, q = y & 1;
    if (g == 1) {
      switch (z) {
        case 0: f = (f & CF) | szp(0xFF); if (y != 6) setR(y, 0xFF, nullptr); break;
        case 1: out(c, y == 6 ? 0 : getR(y, nullptr)); break;
        case 2: adc16(getRP(p, nullptr), !q); break;
        case 3: { uint16_t ad = fetch16(); if (q) setRP(p, rd16(ad), nullptr); else wr16(ad, getRP(p, nullptr)); break; }
        case 4: a = sub8(0, a, 0); break;
        case 5: iff1 = iff2; pc = pop(); break;
        case 6: { static const uint8_t m[8] = { 0, 0, 1, 2, 0, 0, 1, 2 }; im = m[y]; break; }
        default:
          if (y == 0) i = a;
          else if (y == 1) r = a;
          else if (y == 2 || y == 3) { a = y == 2 ? i : r; f = (f & CF) | sz(a) | (iff2 ? PF : 0); }
          else if (y == 4 || y == 5) {                // RRD / RLD
            const uint8_t v = rd(HL());
            if (y == 4) { wr(HL(), (v >> 4) | (a << 4)); a = (a & 0xF0) | (v & 15); }
            else        { wr(HL(), (v << 4) | (a & 15)); a = (a & 0xF0) | (v >> 4); }
            f = (f & CF) | szp(a);
          }
          break;
      }
      return;
    }
    if (g != 2 || y < 4 || z > 3) return;
    const int dir = (y & 1) ? -1 : 1;
    bool again = false;
    if (z == 0) {
      wr(DE(), rd(HL())); setHL(HL() + dir); setDE(DE() + dir); setBC(BC() - 1);
      f = (f & (SF | ZF | CF)) | (BC() ? PF : 0);
      again = BC() != 0;
    } else if (z == 1) {
      const uint8_t v = rd(HL()), res = a - v;
      setHL(HL() + dir); setBC(BC() - 1);
      f = (f & CF) | NF | (res & SF) | (res ? 0 : ZF) | ((a ^ v ^ res) & HF) | (BC() ? PF : 0);
      again = BC() != 0 && res != 0;
    } else {
      if (z == 2) wr(HL(), 0xFF); else out(c, rd(HL()));
      setHL(HL() + dir); b--;
      f = (b ? 0 : ZF) | NF;
      again = b != 0;
    }
    if (y >= 6 && again) pc -= 2;
  }
};
