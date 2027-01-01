#pragma once
#include <WiFi.h>
inline std::string pcLamp;  // what the lamp answers to the broadcast; empty = no lamp
struct WiFiUDP {
  bool sent = false;
  int begin(int) { return 1; } void stop() {}
  int beginPacket(IPAddress, int) { return 1; } size_t write(const uint8_t *, size_t n) { return n; } int endPacket() { sent = pcLamp.size(); return 1; }
  int parsePacket() { return sent ? (int)pcLamp.size() : 0; }
  int read(uint8_t *to, size_t n) { n = min<size_t>(n, pcLamp.size()); memcpy(to, pcLamp.data(), n); sent = false; return (int)n; }
  IPAddress remoteIP() { return IPAddress((uint8_t)pcLamp[3], (uint8_t)pcLamp[2], (uint8_t)pcLamp[1], (uint8_t)pcLamp[0]); }
};
