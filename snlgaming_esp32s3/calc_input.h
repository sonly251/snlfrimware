#pragma once
// Ввод дробей кнопкой a/b: 1-е нажатие — знаменатель (низ), 2-е — числитель (верх), 3-е — целая часть (можно пропустить),
// дальше по кругу. Знак действия, скобка или «=» заканчивают дробь, и можно писать следующее число.
// В строке выражения смешанное число хранится как W_N|D, обычная дробь — как N|D.
#include <string.h>
#include <ctype.h>

static bool   cfOn = false;
static int    cfStage = 0;            // 0 — низ, 1 — верх, 2 — целое
static int    cfStart = 0;            // где в выражении начинается дробь
static String cfW, cfN, cfD;

static String& cfPart() { return cfStage == 0 ? cfD : (cfStage == 1 ? cfN : cfW); }
static void cfRebuild(String& e) {
  String s = e.substring(0, cfStart);
  if (cfW.length() || cfStage == 2) { s += cfW; s += "_"; }
  s += cfN; s += "|"; s += cfD;
  e = s;
}
// есть ли в конце выражения готовая дробь (чтобы снова открыть её для правки)
static bool cfEndsWithFrac(const String& e) {
  int j = e.length();
  while (j > 0 && e[j - 1] && strchr("0123456789.p", e[j - 1])) j--;
  return j > 0 && e[j - 1] == '|';
}
static void cfOpen(String& e) {
  const char* s = e.c_str();
  const int len = e.length();
  cfW = ""; cfN = ""; cfD = "";
  if (cfEndsWithFrac(e)) {
    int bar = len - 1;
    while (s[bar] != '|') bar--;
    const int a = cvLeft(s, 0, bar);
    cfN = e.substring(a, bar); cfD = e.substring(bar + 1);
    cfStart = a;
    if (a > 0 && s[a - 1] == '_') { cfStart = cvLeft(s, 0, a - 1); cfW = e.substring(cfStart, a - 1); }
  } else {                                        // число или скобка перед курсором становятся числителем
    cfStart = cvLeft(s, 0, len);
    cfN = e.substring(cfStart);
  }
  cfOn = true; cfStage = 0;
  cfRebuild(e);
}
static void cfCommit(String& e) {
  if (!cfOn) return;
  if (cfStage == 2 && !cfW.length()) { cfStage = 0; cfRebuild(e); }
  cfOn = false;
}
// true — клавиша обработана вводом дроби; false — обрабатывать как обычно
static bool cfKey(String& e, char key) {
  if (key == '|') {
    if (!cfOn) { if (e.length() < 50) cfOpen(e); }
    else { cfStage = (cfStage + 1) % 3; cfRebuild(e); }
    return true;
  }
  if (key == '<' && !cfOn && cfEndsWithFrac(e)) cfOpen(e);
  if (!cfOn) return false;
  if (isdigit((unsigned char)key) || key == '.' || key == 'p') {
    if (cfStage == 2 && !isdigit((unsigned char)key)) return true;     // целая часть — только цифры
    String& p = cfPart();
    if (p.length() < 9) { p += key; cfRebuild(e); }
    return true;
  }
  if (key == '<') {
    String& p = cfPart();
    if (p.length()) { p.remove(p.length() - 1); cfRebuild(e); }
    else if (cfStage == 0) {                       // низ пуст — убираем черту, число остаётся
      String s = e.substring(0, cfStart);
      if (cfW.length()) { s += cfW; if (cfN.length()) s += "+"; }
      s += cfN; e = s; cfOn = false;
    } else { cfStage--; cfRebuild(e); }
    return true;
  }
  if (key == 'C') { cfOn = false; return false; }
  cfCommit(e);
  return false;
}
