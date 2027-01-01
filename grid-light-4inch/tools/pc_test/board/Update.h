#pragma once
#include <Arduino.h>
struct Updater { size_t written = 0, size = 0; bool begin(size_t n) { size = n; written = 0; return true; } size_t write(uint8_t *, size_t n) { written += n; return n; }
  bool end() { return written == size; } void abort() {} const char *errorString() { return "error"; } };
inline Updater Update;
