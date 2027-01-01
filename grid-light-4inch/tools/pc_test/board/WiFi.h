#pragma once
#include <Arduino.h>
struct IPAddress { int v[4]; IPAddress(int a = 192, int b = 168, int c = 0, int d = 10) : v{a, b, c, d} {}
  String toString() const { return String(v[0]) + "." + v[1] + "." + v[2] + "." + v[3]; } };
#define WL_CONNECTED 3
#define WIFI_SCAN_RUNNING -1
#define WIFI_STA 1
#define WIFI_AUTH_OPEN 0
struct WiFiRadio {
  bool on = true;
  int status() { return on ? WL_CONNECTED : 6; }
  String SSID(int = 0) { return "home-network"; }
  String BSSIDstr() { return ""; }
  int RSSI(int = 0) { return -55; }
  int channel() { return 1; }
  int encryptionType(int) { return 3; }
  IPAddress gatewayIP() { return {}; } IPAddress dnsIP() { return {}; } IPAddress localIP() { return {}; } IPAddress broadcastIP() { return {}; }
  void begin(const char *, const char *) {} void disconnect() {} void mode(int) {}
  void scanDelete() {} int scanComplete() { return 0; } void scanNetworks(bool) {}
};
inline WiFiRadio WiFi;
struct WiFiClient {
  std::string data; size_t pos = 0;
  bool connect(IPAddress, uint16_t, int) { return true; } void stop() {}
  int available() { return (int)(data.size() - pos); } bool connected() { return pos < data.size(); }
  int read(uint8_t *to, size_t n) { n = min<size_t>(n, data.size() - pos); memcpy(to, data.data() + pos, n); pos += n; return (int)n; }
};
