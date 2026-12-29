#pragma once
// Разбор выражений калькулятора: + - * / ^ ( ) . % и r (корень). Приоритеты и скобки учитываются.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>

struct CalcParser {
  const char* p;
  bool ok = true;
  int depth = 0;
  double sum() {
    double v = product();
    while (ok && (*p == '+' || *p == '-')) { char o = *p++; double b = product(); v = (o == '+') ? v + b : v - b; }
    return v;
  }
  double product() {
    double v = unary();
    while (ok) {
      if (*p == '*') { p++; v *= unary(); }
      else if (*p == '/') { p++; double b = unary(); if (b == 0) ok = false; else v /= b; }
      else if (*p && strchr("(rsctlgp", *p)) v *= unary();          // 2(3+1), 2r9
      else break;
    }
    return v;
  }
  double unary() {
    if (++depth > 40) { ok = false; return 0; }
    double v;
    if (*p == '-') { p++; v = -unary(); }
    else v = power();
    depth--;
    return v;
  }
  double power() {
    double v = atom();
    while (ok && (*p == '%' || *p == '!' || *p == '|')) {
      const char o = *p++;
      if (o == '%') v /= 100.0;
      else if (o == '!') {                                 // факториал целого 0..170
        if (v < 0 || v > 170 || v != floor(v)) { ok = false; return 0; }
        double r = 1; for (int i = 2; i <= (int)v; i++) r *= i; v = r;
      } else {                                             // черта дроби: 1|2 — это одно число
        double b = atom(); if (b == 0) { ok = false; return 0; } v /= b;
      }
    }
    if (ok && *p == '^') { p++; v = pow(v, unary()); }
    return v;
  }
  double atom() {
    if (*p == 'r') { p++; double v = unary(); if (v < 0) { ok = false; return 0; } return sqrt(v); }
    if (*p == 'p') { p++; return 3.14159265358979323846; }
    if (*p && strchr("sctlg", *p)) {                       // sin cos tan (в градусах), ln, lg
      const char f = *p++;
      const double a = unary(), rad = a * 3.14159265358979323846 / 180.0;
      double r = 0;
      if (f == 's') r = sin(rad);
      else if (f == 'c') r = cos(rad);
      else if (f == 't') { if (fabs(cos(rad)) < 1e-12) ok = false; else r = tan(rad); }
      else { if (a <= 0) ok = false; else r = (f == 'l') ? log(a) : log10(a); }
      return fabs(r) < 1e-12 ? 0 : r;
    }
    if (*p == '(') {
      p++; double v = sum();
      if (*p == ')') p++; else if (*p) ok = false;            // незакрытая скобка в конце допускается
      return v;
    }
    if (!isdigit((unsigned char)*p) && *p != '.') { ok = false; return 0; }
    double v = 0, k = 0.1; int digits = 0;
    while (isdigit((unsigned char)*p)) { v = v * 10 + (*p++ - '0'); digits++; }
    if (*p == '.') { p++; while (isdigit((unsigned char)*p)) { v += (*p++ - '0') * k; k /= 10; digits++; } }
    if (!digits) ok = false;
    if (ok && *p == '_') {                                 // смешанное число W_N|D
      p++; const double n = atom();
      if (*p != '|') { ok = false; return 0; }
      p++; const double d = atom();
      if (d == 0) { ok = false; return 0; }
      v += n / d;
    }
    return v;
  }
};

static bool calcEval(const char* s, double &out) {
  CalcParser c; c.p = s;
  out = c.sum();
  return c.ok && *c.p == 0 && isfinite(out);
}

// Обыкновенная дробь n/d (d <= 10000) цепными дробями
static bool calcFraction(double v, long &n, long &d) {
  if (fabs(v) > 1e6) return false;
  double x = fabs(v);
  long h0 = 0, h1 = 1, k0 = 1, k1 = 0;
  for (int i = 0; i < 24; i++) {
    double a = floor(x);
    if (a > 1e7) break;
    long h = (long)a * h1 + h0, k = (long)a * k1 + k0;
    if (k > 10000) break;
    h0 = h1; h1 = h; k0 = k1; k1 = k;
    if (fabs((double)h / k - fabs(v)) < 1e-10 * (fabs(v) > 1 ? fabs(v) : 1)) { n = v < 0 ? -h : h; d = k; return true; }
    if (x - a < 1e-12) break;
    x = 1.0 / (x - a);
  }
  return false;
}

// main — крупная строка (дробь или число), sub — смешанное и десятичное представление
static void calcFormat(double v, char* main, int mn, char* sub, int sn) {
  sub[0] = 0;
  long n, d;
  if (calcFraction(v, n, d) && d > 1) {
    snprintf(main, mn, "%ld/%ld", n, d);
    if (labs(n) > d) snprintf(sub, sn, "%ld %ld/%ld = %.6g", n / d, labs(n) % d, d, v);
    else             snprintf(sub, sn, "= %.8g", v);
  } else {
    if (fabs(v) < 1e-12) v = 0;
    snprintf(main, mn, "%.10g", v);
  }
}
