#pragma once
// «Двухэтажный» показ выражения: дроби a|b рисуются как числитель / черта / знаменатель уже во время ввода.
#include <string.h>
#include <ctype.h>

struct CvItem { char num[200], den[64]; bool frac, whole; };
static int cvActive = -1;                  // какая часть дроби сейчас вводится: 0 низ, 1 верх, 2 целое
static CvItem cvIt[40];
static int cvN = 0;

static void cvPretty(const char* s, int n, char* out, int cap) {       // внутренние коды -> читаемый вид
  int k = 0; out[0] = 0;
  for (int i = 0; i < n; i++) {
    char one[2] = {s[i], 0};
    const char* w = s[i] == 's' ? "sin" : s[i] == 'c' ? "cos" : s[i] == 't' ? "tan" : s[i] == 'l' ? "ln" :
                    s[i] == 'g' ? "lg" : s[i] == 'r' ? "sqrt" : s[i] == 'p' ? "pi" : s[i] == '|' ? "/" : one;
    const int m = (int)strlen(w);
    if (k + m >= cap) break;
    memcpy(out + k, w, m + 1); k += m;
  }
}
// начало числителя: число, pi или скобочная группа, стоящие перед чертой
static int cvLeft(const char* s, int from, int bar) {
  int i = bar;
  if (i > from && s[i - 1] == ')') {
    int depth = 0;
    while (i > from) { --i; if (s[i] == ')') depth++; else if (s[i] == '(' && --depth == 0) break; }
    return i;
  }
  while (i > from && (isdigit((unsigned char)s[i - 1]) || s[i - 1] == '.' || s[i - 1] == 'p')) --i;
  return i;
}
static int cvRight(const char* s, int i) {                             // конец знаменателя
  if (s[i] == '(') {
    int depth = 0;
    do { if (s[i] == '(') depth++; else if (s[i] == ')') depth--; i++; } while (s[i] && depth > 0);
    return i;
  }
  while (isdigit((unsigned char)s[i]) || s[i] == '.' || s[i] == 'p') i++;
  return i;
}
static void cvAdd(const char* a, int an, const char* b, int bn, bool frac) {
  if (cvN >= 40 || (!frac && an <= 0)) return;
  CvItem& t = cvIt[cvN++];
  t.frac = frac; t.whole = false;
  cvPretty(a, an, t.num, sizeof(t.num));
  cvPretty(b, bn, t.den, sizeof(t.den));
}
static void cvParse(const char* s) {                                   // дописывает элементы в список
  int done = 0;
  for (int i = 0; s[i]; i++) {
    if (s[i] == '(') {                                                 // (…)|x — вся скобка идёт в числитель
      const int e = cvRight(s, i);
      if (s[e] == '|') i = e - 1;
      continue;
    }
    if (s[i] != '|') continue;
    const int a = cvLeft(s, done, i), b = cvRight(s, i + 1);
    if (a > done && s[a - 1] == '_') {                                 // смешанное число: целая часть перед дробью
      const int w = cvLeft(s, done, a - 1);
      cvAdd(s + done, w - done, "", 0, false);
      if (cvN < 40) { CvItem& t = cvIt[cvN++]; t.frac = false; t.whole = true; cvPretty(s + w, a - 1 - w, t.num, sizeof(t.num)); t.den[0] = 0; }
    } else cvAdd(s + done, a - done, "", 0, false);
    cvAdd(s + a, i - a, s + i + 1, b - i - 1, true);
    done = b; i = b - 1;
  }
  cvAdd(s + done, (int)strlen(s + done), "", 0, false);
}
static int cvItemW(const CvItem& t) {
  int a = (int)strlen(t.num), b = (int)strlen(t.den);
  if (!t.frac) return (t.whole && !a) ? 18 : uiTextW2(t.num) + (t.whole ? 4 : 0);   // ширина с учётом перевода (ERROR → ОШИБКА)
  const int m = a > b ? a : b;
  return (m ? m : 1) * 12 + 8;
}
static int cvWidth() { int w = 0; for (int i = 0; i < cvN; i++) w += cvItemW(cvIt[i]); return w; }
// рисует список с прижатием к правому краю rx; y — верх области высотой 40 px
static void cvDraw(int rx, int y, uint16_t col, uint16_t dim) {
  int x = rx - cvWidth();
  for (int i = 0; i < cvN; i++) {
    const CvItem& t = cvIt[i];
    const int w = cvItemW(t);
    const bool edit = cvActive >= 0 && i >= cvN - 2;
    const bool blink = (millis() / 400) % 2 == 0;
    if (!t.frac) {
      if (t.whole && !t.num[0]) display.drawRect(x + 3, y + 12, 12, 16, (edit && cvActive == 2 && blink) ? uiP.accent : dim);
      else {
        uiText2(x, y + 12, t.num, col);
        if (edit && t.whole && cvActive == 2 && blink) display.fillRect(x + uiTextW2(t.num), y + 11, 2, 17, uiP.accent);
      }
    } else {
      const int mx = x + w / 2;
      const bool last = edit && i == cvN - 1;
      display.fillRect(x + 2, y + 19, w - 4, 2, col);
      for (int part = 0; part < 2; part++) {          // 0 — низ, 1 — верх
        const char* v = part ? t.num : t.den;
        const int ty = part ? y + 1 : y + 23;
        const bool act = last && cvActive == part;
        if (v[0]) {
          uiText2(mx - (int)strlen(v) * 6, ty, v, col);
          if (act && blink) display.fillRect(mx + (int)strlen(v) * 6, ty, 2, 15, uiP.accent);
        } else display.drawRect(mx - 5, ty + 1, 10, 14, (act && blink) ? uiP.accent : dim);
      }
    }
    x += w;
  }
}
