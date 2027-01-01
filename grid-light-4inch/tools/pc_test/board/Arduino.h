// Stands in for the board when the program is tested on a PC: clock, serial port,
// memory, tasks and web replies are all made up. See ../run.py.
#pragma once
#define _USE_MATH_DEFINES
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <time.h>
#define PROGMEM
#define IRAM_ATTR
#include "WString.h"
using std::max;
using std::min;
template <class A, class B> auto max(A a, B b) { return a > (decltype(a + b))b ? (decltype(a + b))a : (decltype(a + b))b; }
using std::isnan;
using std::isfinite;
#define PI 3.14159265358979323846
#define constrain(v, a, b) ((v) < (a) ? (a) : (v) > (b) ? (b) : (v))
typedef bool boolean;
typedef uint8_t byte;

// The clock moves with delay(), and a little when it is read, so nothing has to be waited for.
inline uint32_t pcMillis = 5;
inline time_t pcClock = 1798315758;  // at pcMillis == 0
inline uint32_t millis() { static int reads = 0; if (++reads % 20 == 0) pcMillis++; return pcMillis; }
inline uint32_t micros() { return millis() * 1000; }
inline void delay(uint32_t ms) { pcMillis += ms; }
inline time_t boardTime(time_t *) { return pcClock + pcMillis / 1000; }
struct boardTimeval { long long tv_sec; long tv_usec; };
inline int settimeofday(const boardTimeval *t, void *) { pcClock = t->tv_sec - pcMillis / 1000; return 0; }
#define timeval boardTimeval
#define time(x) boardTime(x)
inline void configTzTime(const char *, const char *, const char *) {}
#ifdef _WIN32
inline struct tm *localtime_r(const time_t *t, struct tm *out) { return localtime_s(out, t) ? nullptr : out; }
#endif
inline size_t strlcpy(char *d, const char *s, size_t n) { if (n) snprintf(d, n, "%s", s); return strlen(s); }

inline uint32_t esp_random() { return (uint32_t)rand() * 32771u ^ rand(); }
inline long random(long n) { return n > 0 ? (long)(esp_random() % n) : 0; }
inline long random(long a, long b) { return a + random(b - a); }
inline void randomSeed(unsigned s) { srand(s); }

struct SerialPort {
  void begin(int) {}
  void setTimeout(int) {}
  int available() { return 0; }
  String readStringUntil(char) { return ""; }
  void printf(const char *f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); }
  void println(const char *s = "") { puts(s); }
  void println(const String &s) { puts(s.c_str()); }
  void print(const String &s) { fputs(s.c_str(), stdout); }
};
inline SerialPort Serial;

struct Restart {};
struct Chip {
  uint32_t getFreePsram() { return 7000000; }
  void restart() { throw Restart(); }
};
inline Chip ESP;

// Tasks and locks: everything runs in one line here.
typedef void *SemaphoreHandle_t;
typedef void *TaskHandle_t;
#define portMAX_DELAY 0xffffffffu
#define pdPASS 1
#define pdTRUE 1
inline int pcLocks = 0;
inline SemaphoreHandle_t xSemaphoreCreateMutex() { return nullptr; }
inline SemaphoreHandle_t xSemaphoreCreateBinary() { return (void *)1; }
inline int xSemaphoreTake(SemaphoreHandle_t s, uint32_t) { if (!s && pcLocks++) { puts("CHECK FAILED lock taken twice"); exit(3); } return 1; }
inline void xSemaphoreGive(SemaphoreHandle_t s) { if (!s) pcLocks--; }
inline int xTaskCreatePinnedToCore(void (*)(void *), const char *, int, void *, int, TaskHandle_t *, int) { return 0; }
inline void xTaskNotifyGive(TaskHandle_t) {}
inline uint32_t ulTaskNotifyTake(int, uint32_t) { return 1; }
inline unsigned uxTaskGetStackHighWaterMark(void *) { return 0; }
inline void vTaskDelete(void *) {}
inline TaskHandle_t xTaskGetCurrentTaskHandle() { return nullptr; }
#define MALLOC_CAP_INTERNAL 1
#define MALLOC_CAP_8BIT 2
#define MALLOC_CAP_SPIRAM 4
inline void *heap_caps_malloc(size_t n, int) { return malloc(n); }
inline void heap_caps_free(void *p) { free(p); }
inline size_t heap_caps_get_free_size(int) { return 0; }
inline bool esp_ptr_internal(const void *) { return true; }
inline void *ps_malloc(size_t n) { return malloc(n); }
inline void *ps_realloc(void *p, size_t n) { return realloc(p, n); }
#define SET_LOOP_TASK_STACK_SIZE(n)
