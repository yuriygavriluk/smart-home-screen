#pragma once
#include <stdio.h>
#include <stdlib.h>
inline char *pcNumber(unsigned long long v, char *s, int base, bool minus) {
  char b[70]; int n = 0;
  do { int d = (int)(v % base); b[n++] = (char)(d < 10 ? '0' + d : 'a' + d - 10); v /= base; } while (v);
  char *o = s;
  if (minus) *o++ = '-';
  while (n) *o++ = b[--n];
  *o = 0;
  return s;
}
inline char *boardLtoa(long long v, char *s, int base) { bool m = v < 0 && base == 10; return pcNumber(m ? -v : v, s, base, m); }
inline char *boardUltoa(unsigned long long v, char *s, int base) { return pcNumber(v, s, base, false); }
#define itoa boardLtoa
#define ltoa boardLtoa
#define lltoa boardLtoa
#define utoa boardUltoa
#define ultoa boardUltoa
#define ulltoa boardUltoa
inline char *dtostrf(double v, int w, unsigned p, char *s) { sprintf(s, "%*.*f", w, (int)p, v); return s; }
