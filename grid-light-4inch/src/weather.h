// The temperature outside at the location (location.h), from open-meteo.com: free,
// no login. Shown beside the clock.
#pragma once

static const uint32_t WEATHER_POLL_MS = 900000, WEATHER_RETRY_MS = 120000, WEATHER_STALE_MS = 2 * 3600000UL;

struct Weather {
  bool     valid = false;
  uint32_t fetchedAt = 0;
  int      place = -1;
  float    degrees = NAN;
};
static Weather weather;

static bool parseWeather(const String &reply, Weather &w) {
  JsonDocument doc;
  if (deserializeJson(doc, reply) || !doc["current"]["temperature_2m"].is<float>()) return false;
  w.degrees = doc["current"]["temperature_2m"];
  w.valid = true;
  return true;
}

static bool updateWeather() {
  if (WiFi.status() != WL_CONNECTED) return false;
  Weather w;
  w.place = currentPlace();
  const Place &p = PLACES[w.place];
  WiFiClientSecure client;
  client.useBuiltinCACertBundle();
  HTTPClient http;
  http.setTimeout(10000);
  if (!http.begin(client, "https://api.open-meteo.com/v1/forecast?current=temperature_2m&latitude=" + String(p.lat / 100.0f, 2) +
                              "&longitude=" + String(p.lon / 100.0f, 2))) return false;
  int status = http.GET();
  bool ok = status == 200 && parseWeather(http.getString(), w);
  http.end();
  if (!ok) { Serial.printf("Weather -> HTTP %d\n", status); return false; }
  w.fetchedAt = millis();
  weather = w;
  Serial.printf("Weather in %s: %.1f\n", p.name, w.degrees);
  return true;
}

// "+3\u00b0"; "--\u00b0" when it is old, missing or of another city.
static bool weatherFresh(const Weather &w) { return w.valid && w.place == currentPlace() && millis() - w.fetchedAt < WEATHER_STALE_MS; }
static String weatherText(const Weather &w) {
  if (!weatherFresh(w)) return "--\u00b0";
  long t = lroundf(w.degrees);
  return (t > 0 ? "+" : "") + String(t) + "\u00b0";
}
