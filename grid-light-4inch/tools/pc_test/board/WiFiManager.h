#pragma once
#include <Arduino.h>
struct WiFiManager { void setTitle(const char *) {} void setShowInfoUpdate(bool) {} void setConfigPortalBlocking(bool) {} void setConfigPortalTimeout(int) {}
  void startConfigPortal(const char *, const char *) {} void stopConfigPortal() {} bool process() { return false; } };
