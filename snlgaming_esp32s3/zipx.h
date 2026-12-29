#ifndef _zipx_h
#define _zipx_h

#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#if defined(ESP32)
  #include <esp_heap_caps.h>
#endif

#define ZX_WINDOW   32768
#define ZX_INBUF    512
#define ZX_NAME_MAX 200

// ошибки
#define ZX_OK        0
#define ZX_E_EOF    -1     // обрезанный архив
#define ZX_E_DATA   -2     // повреждённые данные
#define ZX_E_WRITE  -3     // ошибка записи или отмена
#define ZX_E_UNSUP  -4     // не поддерживается (шифрование, ZIP64, другой метод)
#define ZX_E_CRC    -5     // не сошлась контрольная сумма

struct ZxIO {
  void*    ctx;
  int      (*read)(void* ctx, uint8_t* buf, size_t n);   // сколько байт прочитано
  bool     (*seek)(void* ctx, uint32_t pos);
  uint32_t size;
};

struct ZxArchive {
  ZxIO     io;
  uint32_t cdPos;        // где следующая запись центрального каталога
  uint16_t remaining;    // сколько записей осталось
  uint16_t total;
};

struct ZxEntry {
  char     name[ZX_NAME_MAX + 1];
  bool     nameTooLong;
  bool     isDir;
  uint16_t flags;
  uint16_t method;
  uint32_t crc;
  uint32_t csize, usize;
  uint32_t lhOff;
};

// рабочая память распаковщика (выделяется через zxWorkAlloc, не на стеке!)
struct ZxWork {
  uint8_t* seg[ZX_WINDOW / 1024];   // окно: до 32 сегментов
  uint8_t* own;                     // != NULL — окно выделено одним куском
  uint8_t  segShift;                // размер сегмента: 15 (32 КБ), 12 (4 КБ), 10 (1 КБ)
  uint8_t  inbuf[ZX_INBUF];
  uint16_t lcount[16], lsymbol[288];
  uint16_t dcount[16], dsymbol[30];
  // состояние чтения
  ZxIO*    io;
  uint32_t inLeft;       // сколько сжатых байт ещё можно читать
  int      inPos, inLen;
  uint32_t bitbuf; int bitcnt;
  // состояние вывода
  uint32_t outCount, flushed;
  bool     (*write)(void* ctx, const uint8_t* buf, size_t n);
  void*    wctx;
  int      err;
};

// ---------- чтение структуры архива ----------
static inline uint16_t zxU16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static inline uint32_t zxU32(const uint8_t* p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

// ---------- рабочая память: окно можно собрать из сегментов ----------
static uint8_t* zxMemAlloc(size_t n) {
#if defined(ESP32)
  uint8_t* p = (uint8_t*)heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);   // PSRAM, если есть
  if (p) return p;
  return (uint8_t*)heap_caps_malloc(n, MALLOC_CAP_8BIT);                             // обычная RAM
#else
  return (uint8_t*)malloc(n);
#endif
}

static void zxWorkFree(ZxWork* w) {
  if (!w) return;
  if (w->own) free(w->own);
  else if (w->segShift) {
    uint32_t n = (uint32_t)ZX_WINDOW >> w->segShift;
    for (uint32_t i = 0; i < n; i++) { if (w->seg[i]) { free(w->seg[i]); w->seg[i] = NULL; } }
  }
  free(w);
}

// 32 КБ одним куском -> 8 x 4 КБ -> 32 x 1 КБ. Возвращает NULL, только если
// не нашлось даже 1 КБ — тогда RAM действительно кончилась.
static ZxWork* zxWorkAlloc(void) {
  ZxWork* w = (ZxWork*)zxMemAlloc(sizeof(ZxWork));
  if (!w) return NULL;
  memset(w, 0, sizeof(ZxWork));

  uint8_t* big = zxMemAlloc(ZX_WINDOW);
  if (big) {                                            // быстрый путь: целое окно
    w->own = big; w->segShift = 15; w->seg[0] = big;
    return w;
  }
  static const uint8_t shifts[2] = {12, 10};            // 4 КБ, затем 1 КБ
  for (int k = 0; k < 2; k++) {
    const uint8_t  sh = shifts[k];
    const uint32_t n = (uint32_t)ZX_WINDOW >> sh, sz = 1u << sh;
    uint32_t i;
    for (i = 0; i < n; i++) {
      uint8_t* q = zxMemAlloc(sz);
      if (!q) break;
      w->seg[i] = q;
    }
    if (i == n) { w->segShift = sh; return w; }
    while (i > 0) { i--; free(w->seg[i]); w->seg[i] = NULL; }
  }
  free(w);
  return NULL;
}

// доступ к окну по «бесконечному» индексу — маска внутрь не выходит
static inline uint8_t zxWinGet(const ZxWork* w, uint32_t i) {
  i &= (ZX_WINDOW - 1);
  return w->seg[i >> w->segShift][i & ((1u << w->segShift) - 1)];
}
static inline void zxWinSet(ZxWork* w, uint32_t i, uint8_t b) {
  i &= (ZX_WINDOW - 1);
  w->seg[i >> w->segShift][i & ((1u << w->segShift) - 1)] = b;
}

static bool zxOpen(ZxArchive& z, const ZxIO& io) {
  z.io = io;
  if (io.size < 22) return false;
  uint8_t buf[1024 + 22];
  // End Of Central Directory ищем в хвосте файла (комментарий до 64 КБ читаем кусками)
  uint32_t back = 0;
  const uint32_t maxBack = (io.size < 65557u) ? io.size : 65557u;
  while (back < maxBack) {
    uint32_t chunk = sizeof(buf);
    uint32_t start = (io.size > back + chunk) ? io.size - back - chunk : 0;
    uint32_t len = io.size - back - start;
    if (!io.seek(io.ctx, start)) return false;
    if (io.read(io.ctx, buf, len) != (int)len) return false;
    for (int i = (int)len - 22; i >= 0; i--) {
      if (buf[i] == 0x50 && buf[i + 1] == 0x4b && buf[i + 2] == 0x05 && buf[i + 3] == 0x06) {
        uint16_t n = zxU16(buf + i + 10);
        uint32_t cdOff = zxU32(buf + i + 16);
        if (n == 0xFFFF || cdOff == 0xFFFFFFFFu) return false;        // ZIP64
        if (cdOff >= io.size) return false;
        z.total = z.remaining = n;
        z.cdPos = cdOff;
        return true;
      }
    }
    if (start == 0) break;
    back += len - 21;                                                  // небольшое перекрытие
  }
  return false;
}

static bool zxNext(ZxArchive& z, ZxEntry& e) {
  if (z.remaining == 0) return false;
  uint8_t h[46];
  if (!z.io.seek(z.io.ctx, z.cdPos) || z.io.read(z.io.ctx, h, 46) != 46) return false;
  if (zxU32(h) != 0x02014b50u) return false;
  e.flags  = zxU16(h + 8);
  e.method = zxU16(h + 10);
  e.crc    = zxU32(h + 16);
  e.csize  = zxU32(h + 20);
  e.usize  = zxU32(h + 24);
  uint16_t nlen = zxU16(h + 28), elen = zxU16(h + 30), clen = zxU16(h + 32);
  e.lhOff  = zxU32(h + 42);
  e.nameTooLong = nlen > ZX_NAME_MAX;
  size_t take = e.nameTooLong ? ZX_NAME_MAX : nlen;
  if (z.io.read(z.io.ctx, (uint8_t*)e.name, take) != (int)take) return false;
  e.name[take] = 0;
  e.isDir = (nlen > 0 && !e.nameTooLong && e.name[nlen - 1] == '/');
  z.cdPos += 46u + nlen + elen + clen;
  z.remaining--;
  return true;
}

// ---------- inflate ----------
static int zxGetByte(ZxWork* w) {
  if (w->inPos >= w->inLen) {
    if (w->inLeft == 0) return -1;
    size_t want = w->inLeft < ZX_INBUF ? w->inLeft : ZX_INBUF;
    int n = w->io->read(w->io->ctx, w->inbuf, want);
    if (n <= 0) return -1;
    w->inLeft -= n; w->inPos = 0; w->inLen = n;
  }
  return w->inbuf[w->inPos++];
}

static int zxBits(ZxWork* w, int need) {
  uint32_t v = w->bitbuf;
  while (w->bitcnt < need) {
    int b = zxGetByte(w);
    if (b < 0) { w->err = ZX_E_EOF; return 0; }
    v |= (uint32_t)b << w->bitcnt;
    w->bitcnt += 8;
  }
  w->bitbuf = v >> need;
  w->bitcnt -= need;
  return (int)(v & ((1u << need) - 1));
}

// сброс накопленного окна наружу (flushed .. outCount); пишем кусками не больше сегмента
static bool zxFlush(ZxWork* w) {
  const uint32_t mask = (1u << w->segShift) - 1;
  while (w->flushed < w->outCount) {
    uint32_t off = w->flushed & (ZX_WINDOW - 1);
    uint32_t n = w->outCount - w->flushed;
    uint32_t room = (uint32_t)(1u << w->segShift) - (off & mask);
    if (n > room) n = room;
    if (!w->write(w->wctx, w->seg[off >> w->segShift] + (off & mask), n)) { w->err = ZX_E_WRITE; return false; }
    w->flushed += n;
  }
  return true;
}

static inline bool zxPut(ZxWork* w, uint8_t b) {
  zxWinSet(w, w->outCount, b);
  w->outCount++;
  // окно ещё не затёрло несброшенные данные? сбрасываем при заполнении 32 КБ
  if (w->outCount - w->flushed >= ZX_WINDOW) return zxFlush(w);
  return true;
}

struct ZxHuff { uint16_t* count; uint16_t* symbol; };

static int zxConstruct(ZxHuff& h, const uint8_t* length, int n) {
  int len, symbol, left;
  uint16_t offs[16];
  for (len = 0; len <= 15; len++) h.count[len] = 0;
  for (symbol = 0; symbol < n; symbol++) h.count[length[symbol]]++;
  if (h.count[0] == n) return 0;
  left = 1;
  for (len = 1; len <= 15; len++) {
    left <<= 1;
    left -= h.count[len];
    if (left < 0) return left;               // переподписан
  }
  offs[1] = 0;
  for (len = 1; len < 15; len++) offs[len + 1] = offs[len] + h.count[len];
  for (symbol = 0; symbol < n; symbol++)
    if (length[symbol] != 0) h.symbol[offs[length[symbol]]++] = symbol;
  return left;                                // >0 — неполный код
}

static int zxDecode(ZxWork* w, const ZxHuff& h) {
  int code = 0, first = 0, index = 0;
  for (int len = 1; len <= 15; len++) {
    code |= zxBits(w, 1);
    if (w->err) return -1;
    int count = h.count[len];
    if (code - count < first) return h.symbol[index + (code - first)];
    index += count;
    first += count;
    first <<= 1;
    code <<= 1;
  }
  w->err = ZX_E_DATA;
  return -1;
}

static const uint16_t ZX_LBASE[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
static const uint16_t ZX_LEXT[29]  = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
static const uint16_t ZX_DBASE[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
static const uint16_t ZX_DEXT[30]  = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};

static bool zxCodes(ZxWork* w, const ZxHuff& lc, const ZxHuff& dc) {
  for (;;) {
    int sym = zxDecode(w, lc);
    if (w->err) return false;
    if (sym < 256) { if (!zxPut(w, (uint8_t)sym)) return false; }
    else if (sym == 256) return true;
    else {
      sym -= 257;
      if (sym >= 29) { w->err = ZX_E_DATA; return false; }
      int len = ZX_LBASE[sym] + zxBits(w, ZX_LEXT[sym]);
      if (w->err) return false;
      int ds = zxDecode(w, dc);
      if (w->err) return false;
      if (ds < 0 || ds >= 30) { w->err = ZX_E_DATA; return false; }
      uint32_t dist = ZX_DBASE[ds] + zxBits(w, ZX_DEXT[ds]);
      if (w->err) return false;
      if (dist > w->outCount) { w->err = ZX_E_DATA; return false; }
      while (len--) {
        uint8_t b = zxWinGet(w, w->outCount - dist);
        if (!zxPut(w, b)) return false;
      }
    }
  }
}

static bool zxBlockStored(ZxWork* w) {
  w->bitbuf = 0; w->bitcnt = 0;
  int b0 = zxGetByte(w), b1 = zxGetByte(w), b2 = zxGetByte(w), b3 = zxGetByte(w);
  if (b3 < 0) { w->err = ZX_E_EOF; return false; }
  unsigned len = b0 | (b1 << 8), nlen = b2 | (b3 << 8);
  if ((len ^ 0xFFFF) != nlen) { w->err = ZX_E_DATA; return false; }
  while (len--) {
    int b = zxGetByte(w);
    if (b < 0) { w->err = ZX_E_EOF; return false; }
    if (!zxPut(w, (uint8_t)b)) return false;
  }
  return true;
}

static bool zxBlockFixed(ZxWork* w) {
  uint8_t lengths[288];
  int s;
  for (s = 0; s < 144; s++) lengths[s] = 8;
  for (; s < 256; s++) lengths[s] = 9;
  for (; s < 280; s++) lengths[s] = 7;
  for (; s < 288; s++) lengths[s] = 8;
  ZxHuff lc = { w->lcount, w->lsymbol };
  zxConstruct(lc, lengths, 288);
  for (s = 0; s < 30; s++) lengths[s] = 5;
  ZxHuff dc = { w->dcount, w->dsymbol };
  zxConstruct(dc, lengths, 30);
  return zxCodes(w, lc, dc);
}

static bool zxBlockDynamic(ZxWork* w) {
  static const uint8_t order[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
  uint8_t lengths[320];
  int nlen = zxBits(w, 5) + 257;
  int ndist = zxBits(w, 5) + 1;
  int ncode = zxBits(w, 4) + 4;
  if (w->err) return false;
  if (nlen > 286 || ndist > 30) { w->err = ZX_E_DATA; return false; }
  int idx;
  for (idx = 0; idx < ncode; idx++) lengths[order[idx]] = (uint8_t)zxBits(w, 3);
  for (; idx < 19; idx++) lengths[order[idx]] = 0;
  if (w->err) return false;
  uint16_t cc[16], cs[19];
  ZxHuff cl = { cc, cs };
  if (zxConstruct(cl, lengths, 19) != 0) { w->err = ZX_E_DATA; return false; }
  idx = 0;
  while (idx < nlen + ndist) {
    int sym = zxDecode(w, cl);
    if (w->err) return false;
    if (sym < 16) lengths[idx++] = (uint8_t)sym;
    else {
      int len = 0, rep;
      if (sym == 16) {
        if (idx == 0) { w->err = ZX_E_DATA; return false; }
        len = lengths[idx - 1];
        rep = 3 + zxBits(w, 2);
      } else if (sym == 17) rep = 3 + zxBits(w, 3);
      else rep = 11 + zxBits(w, 7);
      if (w->err) return false;
      if (idx + rep > nlen + ndist) { w->err = ZX_E_DATA; return false; }
      while (rep--) lengths[idx++] = (uint8_t)len;
    }
  }
  if (lengths[256] == 0) { w->err = ZX_E_DATA; return false; }
  ZxHuff lc = { w->lcount, w->lsymbol };
  int e = zxConstruct(lc, lengths, nlen);
  if (e < 0 || (e > 0 && nlen - lc.count[0] != 1)) { w->err = ZX_E_DATA; return false; }
  ZxHuff dc = { w->dcount, w->dsymbol };
  e = zxConstruct(dc, lengths + nlen, ndist);
  if (e < 0 || (e > 0 && ndist - dc.count[0] != 1)) { w->err = ZX_E_DATA; return false; }
  return zxCodes(w, lc, dc);
}

// Распаковывает одну запись. Данные отдаёт через write(); crc сверяет вызывающий.
static int zxExtract(ZxArchive& z, const ZxEntry& e, ZxWork* w,
                     bool (*write)(void*, const uint8_t*, size_t), void* wctx) {
  if (e.flags & 1) return ZX_E_UNSUP;                              // шифрование
  if (e.csize == 0xFFFFFFFFu || e.usize == 0xFFFFFFFFu) return ZX_E_UNSUP;   // ZIP64
  if (e.method != 0 && e.method != 8) return ZX_E_UNSUP;

  uint8_t lh[30];
  if (!z.io.seek(z.io.ctx, e.lhOff) || z.io.read(z.io.ctx, lh, 30) != 30) return ZX_E_EOF;
  if (zxU32(lh) != 0x04034b50u) return ZX_E_DATA;
  uint32_t dataOff = e.lhOff + 30u + zxU16(lh + 26) + zxU16(lh + 28);
  if (!z.io.seek(z.io.ctx, dataOff)) return ZX_E_EOF;

  w->io = &z.io;
  w->inLeft = e.csize; w->inPos = w->inLen = 0;
  w->bitbuf = 0; w->bitcnt = 0;
  w->outCount = w->flushed = 0;
  w->write = write; w->wctx = wctx; w->err = ZX_OK;

  if (e.method == 0) {
    for (uint32_t i = 0; i < e.csize; i++) {
      int b = zxGetByte(w);
      if (b < 0) return ZX_E_EOF;
      if (!zxPut(w, (uint8_t)b)) return w->err;
    }
    return zxFlush(w) ? ZX_OK : w->err;
  }

  int last;
  do {
    feedLoopWDT();
    last = zxBits(w, 1);
    int type = zxBits(w, 2);
    if (w->err) return w->err;
    bool ok;
    if (type == 0) ok = zxBlockStored(w);
    else if (type == 1) ok = zxBlockFixed(w);
    else if (type == 2) ok = zxBlockDynamic(w);
    else { w->err = ZX_E_DATA; ok = false; }
    if (!ok) return w->err ? w->err : ZX_E_DATA;
  } while (!last);
  if (!zxFlush(w)) return w->err;
  if (w->outCount != e.usize) return ZX_E_DATA;
  return ZX_OK;
}

// CRC-32 (по полубайту — таблица на 16 значений)
static uint32_t zxCrc(uint32_t crc, const uint8_t* p, size_t n) {
  static const uint32_t t[16] = {
    0x00000000,0x1DB71064,0x3B6E20C8,0x26D930AC,0x76DC4190,0x6B6B51F4,0x4DB26158,0x5005713C,
    0xEDB88320,0xF00F9344,0xD6D6A3E8,0xCB61B38C,0x9B64C2B0,0x86D3D2D4,0xA00AE278,0xBDBDF21C };
  crc = ~crc;
  while (n--) {
    crc ^= *p++;
    crc = t[crc & 15] ^ (crc >> 4);
    crc = t[crc & 15] ^ (crc >> 4);
  }
  return ~crc;
}

#endif
