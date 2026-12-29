#ifndef _snl_bmp_loader_h
#define _snl_bmp_loader_h
// ============================================================================
//  bmp_loader.h — цветной BMP любого размера -> кадр RGB565 320x170 (старший байт первым).
//
//  * Форматы: 1/4/8 бит с палитрой, 16 бит (5-5-5 и 5-6-5), 24 бита, 32 бита (альфа игнорируется);
//    сжатие: без сжатия (BI_RGB) и BITFIELDS. RLE не поддерживается. Строки сверху вниз и снизу вверх.
//  * Картинка вписывается в 320x170 с сохранением пропорций (больше — уменьшается, меньше — увеличивается),
//    поля — чёрные, по центру. Уменьшение делается усреднением до 4x4 точек на пиксель экрана, поэтому
//    даже большое фото с телефона читается быстро: с карты берутся только нужные строки (не больше 4 на
//    строку экрана), а не весь файл.
//  * Файл читается через seek по строкам, в памяти — одна строка файла (до 64 КБ, PSRAM) и кадр 106 КБ (PSRAM).
// ============================================================================

#include <FS.h>
#include <esp_heap_caps.h>

#define BMP_OUT_W      320
#define BMP_OUT_H      170
#define BMP_OUT_BYTES  (BMP_OUT_W * BMP_OUT_H * 2)

enum { BMP_OK = 0, BMP_E_OPEN, BMP_E_FORMAT, BMP_E_UNSUPPORTED, BMP_E_READ, BMP_E_MEM, BMP_E_CANCEL };

// Короткое имя причины ошибки для экрана (до 14 символов).
static const char* bmpErrName(int e) {
  switch (e) {
    case BMP_OK:            return "OK";
    case BMP_E_OPEN:        return "CANT OPEN";
    case BMP_E_FORMAT:      return "NOT A BMP";
    case BMP_E_UNSUPPORTED: return "BMP UNSUPPORTED";
    case BMP_E_READ:        return "READ ERROR";
    case BMP_E_MEM:         return "NO MEMORY";
    case BMP_E_CANCEL:      return "CANCELLED";
  }
  return "ERROR";
}

// Большой буфер: сначала PSRAM, если её нет — обычная куча.
static uint8_t* bmpAlloc(size_t n) {
  void* p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!p) p = malloc(n);
  return (uint8_t*)p;
}

struct BmpFmt {
  uint16_t bpp;
  bool     masks;            // каналы берутся по маскам (16 бит и 32 бита с BITFIELDS, 16 бит всегда)
  uint32_t mask[3];          // R, G, B
  uint8_t  shift[3], bits[3];
  uint8_t  pal[256][3];      // R, G, B
};

static inline uint8_t bmpScale8(uint32_t v, uint8_t bits) {
  if (bits == 0) return 0;
  if (bits == 8) return (uint8_t)v;
  if (bits > 8)  return (uint8_t)(v >> (bits - 8));
  return (uint8_t)((v * 255u) / ((1u << bits) - 1u));
}

static void bmpSetMask(BmpFmt& F, int ch, uint32_t m) {
  F.mask[ch] = m;
  uint8_t sh = 0, bt = 0;
  if (m) {
    while (!((m >> sh) & 1u)) sh++;
    while (((m >> (sh + bt)) & 1u) && (sh + bt) < 32) bt++;
  }
  F.shift[ch] = sh;
  F.bits[ch]  = bt;
}

static inline void bmpPixel(const uint8_t* row, int x, const BmpFmt& F, uint8_t& r, uint8_t& g, uint8_t& b) {
  switch (F.bpp) {
    case 24: { const uint8_t* p = row + (size_t)x * 3; b = p[0]; g = p[1]; r = p[2]; return; }
    case 8:  { const uint8_t* q = F.pal[row[x]]; r = q[0]; g = q[1]; b = q[2]; return; }
    case 4:  { uint8_t v = row[x >> 1]; v = (x & 1) ? (v & 0x0F) : (v >> 4); const uint8_t* q = F.pal[v]; r = q[0]; g = q[1]; b = q[2]; return; }
    case 1:  { uint8_t v = (row[x >> 3] >> (7 - (x & 7))) & 1; const uint8_t* q = F.pal[v]; r = q[0]; g = q[1]; b = q[2]; return; }
    case 16: {
      uint32_t v = (uint32_t)row[x * 2] | ((uint32_t)row[x * 2 + 1] << 8);
      r = bmpScale8((v & F.mask[0]) >> F.shift[0], F.bits[0]);
      g = bmpScale8((v & F.mask[1]) >> F.shift[1], F.bits[1]);
      b = bmpScale8((v & F.mask[2]) >> F.shift[2], F.bits[2]);
      return;
    }
    default: {   // 32
      const uint8_t* p = row + (size_t)x * 4;
      if (!F.masks) { b = p[0]; g = p[1]; r = p[2]; return; }
      uint32_t v = (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
      r = bmpScale8((v & F.mask[0]) >> F.shift[0], F.bits[0]);
      g = bmpScale8((v & F.mask[1]) >> F.shift[1], F.bits[1]);
      b = bmpScale8((v & F.mask[2]) >> F.shift[2], F.bits[2]);
      return;
    }
  }
}


// Основная функция: читает BMP из f (с начала) и пишет кадр 320x170 RGB565 BE в out (BMP_OUT_BYTES байт).
// cancel() — необязательный опрос отмены (например, кнопка BACK), вызывается раз на строку экрана;
// progress(pct) — необязательный показ процента.
static int bmpLoadRgb565(File& f, uint8_t* out, bool (*cancel)() = nullptr, void (*progress)(int) = nullptr) {
  if (!f || !out) return BMP_E_OPEN;
  const uint32_t fsize = (uint32_t)f.size();
  uint8_t hd[70];
  if (!f.seek(0) || f.read(hd, 54) != 54) return BMP_E_READ;
  if (hd[0] != 'B' || hd[1] != 'M') return BMP_E_FORMAT;
  auto u32 = [&](int o) { return (uint32_t)hd[o] | ((uint32_t)hd[o + 1] << 8) | ((uint32_t)hd[o + 2] << 16) | ((uint32_t)hd[o + 3] << 24); };
  const uint32_t dataOff = u32(10);
  const uint32_t dibSize = u32(14);
  if (dibSize < 40) return BMP_E_UNSUPPORTED;                       // старый OS/2-заголовок (12 байт) не поддерживаем
  int32_t bw = (int32_t)u32(18), bh = (int32_t)u32(22);
  const uint16_t bpp = (uint16_t)(hd[28] | (hd[29] << 8));
  const uint32_t comp = u32(30);
  const uint32_t clrUsed = u32(46);
  const bool topDown = bh < 0;
  if (bh < 0) bh = -bh;
  if (bw <= 0 || bh <= 0 || bw > 16384 || bh > 16384) return BMP_E_FORMAT;
  if (!(bpp == 1 || bpp == 4 || bpp == 8 || bpp == 16 || bpp == 24 || bpp == 32)) return BMP_E_UNSUPPORTED;
  if (comp != 0 && comp != 3 && comp != 6) return BMP_E_UNSUPPORTED;        // RLE и прочее — нет
  if ((comp == 3 || comp == 6) && bpp != 16 && bpp != 32) return BMP_E_UNSUPPORTED;

  BmpFmt* F = (BmpFmt*)bmpAlloc(sizeof(BmpFmt));
  if (!F) return BMP_E_MEM;
  memset(F, 0, sizeof(BmpFmt));
  F->bpp = bpp;

  if (bpp == 16 || bpp == 32) {
    if (comp == 3 || comp == 6) {
      uint8_t m[12];
      if (!f.seek(54) || f.read(m, 12) != 12) { free(F); return BMP_E_READ; }
      for (int i = 0; i < 3; i++) bmpSetMask(*F, i, (uint32_t)m[i * 4] | ((uint32_t)m[i * 4 + 1] << 8) | ((uint32_t)m[i * 4 + 2] << 16) | ((uint32_t)m[i * 4 + 3] << 24));
      F->masks = true;
    } else if (bpp == 16) {
      bmpSetMask(*F, 0, 0x7C00); bmpSetMask(*F, 1, 0x03E0); bmpSetMask(*F, 2, 0x001F);   // 5-5-5 по умолчанию
      F->masks = true;
    }
  }
  if (bpp <= 8) {
    uint32_t n = clrUsed ? clrUsed : (1u << bpp);
    if (n > 256) n = 256;
    uint8_t q[4];
    if (!f.seek(14 + dibSize)) { free(F); return BMP_E_READ; }
    for (uint32_t i = 0; i < n; i++) {
      if (f.read(q, 4) != 4) { free(F); return BMP_E_READ; }
      F->pal[i][0] = q[2]; F->pal[i][1] = q[1]; F->pal[i][2] = q[0];
    }
  }

  const uint32_t rowSize = (((uint32_t)bw * bpp + 31) / 32) * 4;
  if ((uint64_t)dataOff + (uint64_t)rowSize * (uint32_t)bh > (uint64_t)fsize) { free(F); return BMP_E_FORMAT; }   // файл обрезан

  // Размер на экране: вписываем с сохранением пропорций
  int dw, dh;
  if ((int64_t)bw * BMP_OUT_H > (int64_t)bh * BMP_OUT_W) {
    dw = BMP_OUT_W; dh = (int)(((int64_t)bh * BMP_OUT_W + bw / 2) / bw);
  } else {
    dh = BMP_OUT_H; dw = (int)(((int64_t)bw * BMP_OUT_H + bh / 2) / bh);
  }
  if (dw < 1) dw = 1; if (dh < 1) dh = 1;
  if (dw > BMP_OUT_W) dw = BMP_OUT_W; if (dh > BMP_OUT_H) dh = BMP_OUT_H;
  const int ox = (BMP_OUT_W - dw) / 2, oy = (BMP_OUT_H - dh) / 2;

  // Рабочие массивы (~10 КБ) берём из кучи: на стеке loop() (8 КБ по умолчанию) они переполняли его -> перезагрузка
  static const int MAXS = 4;
  struct BmpWork {
    int      colN[BMP_OUT_W];
    int      colX[BMP_OUT_W][MAXS];
    uint32_t accR[BMP_OUT_W], accG[BMP_OUT_W], accB[BMP_OUT_W];
  };
  uint8_t* row = bmpAlloc(rowSize);
  BmpWork* wk = (BmpWork*)bmpAlloc(sizeof(BmpWork));
  if (!row || !wk) { free(row); free(wk); free(F); return BMP_E_MEM; }
  int      (&colN)[BMP_OUT_W]       = wk->colN;
  int      (&colX)[BMP_OUT_W][MAXS] = wk->colX;
  uint32_t (&accR)[BMP_OUT_W]       = wk->accR;
  uint32_t (&accG)[BMP_OUT_W]       = wk->accG;
  uint32_t (&accB)[BMP_OUT_W]       = wk->accB;
  memset(out, 0, BMP_OUT_BYTES);

  // Для каждого столбца экрана заранее считаем, какие столбцы файла усреднять (до 4)
  for (int dx = 0; dx < dw; dx++) {
    int x0 = (int)(((int64_t)dx * bw) / dw);
    int x1 = (int)(((int64_t)(dx + 1) * bw) / dw);
    if (x1 <= x0) x1 = x0 + 1;
    if (x1 > bw) x1 = bw;
    int span = x1 - x0;
    int n = span < MAXS ? span : MAXS;
    colN[dx] = n;
    for (int k = 0; k < n; k++) colX[dx][k] = x0 + (k * span + span / 2) / n;
  }

  int result = BMP_OK;
  for (int dy = 0; dy < dh; dy++) {
    if (cancel && cancel()) { result = BMP_E_CANCEL; break; }
    if (progress && (dy & 7) == 0) progress(dy * 100 / dh);

    int y0 = (int)(((int64_t)dy * bh) / dh);
    int y1 = (int)(((int64_t)(dy + 1) * bh) / dh);
    if (y1 <= y0) y1 = y0 + 1;
    if (y1 > bh) y1 = bh;
    int span = y1 - y0;
    int nr = span < MAXS ? span : MAXS;

    for (int dx = 0; dx < dw; dx++) accR[dx] = accG[dx] = accB[dx] = 0;
    for (int k = 0; k < nr; k++) {
      int sy = y0 + (k * span + span / 2) / nr;
      uint32_t fileRow = topDown ? (uint32_t)sy : (uint32_t)(bh - 1 - sy);
      if (!f.seek(dataOff + fileRow * rowSize) || f.read(row, rowSize) != (int)rowSize) { result = BMP_E_READ; break; }
      for (int dx = 0; dx < dw; dx++) {
        for (int c = 0; c < colN[dx]; c++) {
          uint8_t r, g, b;
          bmpPixel(row, colX[dx][c], *F, r, g, b);
          accR[dx] += r; accG[dx] += g; accB[dx] += b;
        }
      }
    }
    if (result != BMP_OK) break;

    uint8_t* d = out + (((size_t)(oy + dy) * BMP_OUT_W) + ox) * 2;
    for (int dx = 0; dx < dw; dx++) {
      uint32_t cnt = (uint32_t)nr * (uint32_t)colN[dx];
      uint8_t r = (uint8_t)((accR[dx] + cnt / 2) / cnt);
      uint8_t g = (uint8_t)((accG[dx] + cnt / 2) / cnt);
      uint8_t b = (uint8_t)((accB[dx] + cnt / 2) / cnt);
      uint16_t c565 = (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
      d[dx * 2] = (uint8_t)(c565 >> 8);
      d[dx * 2 + 1] = (uint8_t)c565;
    }
  }
  if (progress && result == BMP_OK) progress(100);
  free(wk);
  free(row);
  free(F);
  return result;
}

#endif
