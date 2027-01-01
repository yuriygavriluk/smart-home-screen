#pragma once
#include <Arduino.h>
inline std::map<std::string, std::string> pcMemory;  // the board's own memory
class Preferences {
  std::string space;
  std::string at(const char *k) { return space + "/" + k; }
 public:
  bool begin(const char *s, bool = false) { space = s; if (space.size() > 15) exit(4); return true; }
  void end() {}
  bool isKey(const char *k) { return pcMemory.count(at(k)); }
  String getString(const char *k, const char *d = "") { return isKey(k) ? String(pcMemory[at(k)].c_str()) : String(d); }
  size_t putString(const char *k, const String &v) { pcMemory[at(k)] = v.c_str(); return v.length(); }
  int getInt(const char *k, int d = 0) { return isKey(k) ? atoi(pcMemory[at(k)].c_str()) : d; }
  size_t putInt(const char *k, int v) { pcMemory[at(k)] = std::to_string(v); return 4; }
  uint32_t getUInt(const char *k, uint32_t d = 0) { return getInt(k, d); }
  size_t putUInt(const char *k, uint32_t v) { return putInt(k, v); }
  uint8_t getUChar(const char *k, uint8_t d = 0) { return getInt(k, d); }
  size_t putUChar(const char *k, uint8_t v) { return putInt(k, v); }
};
