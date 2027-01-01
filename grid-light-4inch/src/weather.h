// The temperature outside, and whether rain or snow is coming in the next 6 hours, at the location (location.h), from open-meteo.com: free,
// no login. Shown beside the clock.
#pragma once

static const uint32_t WEATHER_POLL_MS = 900000, WEATHER_RETRY_MS = 120000, WEATHER_STALE_MS = 2 * 3600000UL;
static const int RAIN_CHANCE = 30;  // percent

struct Weather {
  bool     valid = false;
  uint32_t fetchedAt = 0;
  int      place = -1;
  float    degrees = NAN;
  bool     rain = false, snow = false;  // expected in the next 6 hours
};
static Weather weather;

static bool parseWeather(const String &reply, Weather &w) {
  JsonDocument doc;
  if (deserializeJson(doc, reply) || !doc["current"]["temperature_2m"].is<float>()) return false;
  w.degrees = doc["current"]["temperature_2m"];
  w.valid = true;
  // Each value is the sum of the hour before its time. The first is over already; the
  // other seven reach at least 6 hours ahead. Less than RAIN_CHANCE is not worth an umbrella.
  JsonObjectConst h = doc["hourly"];
  for (size_t i = 1; i < h["rain"].size(); i++) {
    if ((h["precipitation_probability"][i] | 100) < RAIN_CHANCE) continue;
    w.rain |= (h["rain"][i] | 0.0f) + (h["showers"][i] | 0.0f) > .05f;  // mm
    w.snow |= (h["snowfall"][i] | 0.0f) > .05f;                         // cm
  }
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
  if (!http.begin(client, "https://api.open-meteo.com/v1/forecast?current=temperature_2m&hourly=rain,showers,snowfall,precipitation_probability"
                              "&forecast_hours=8&latitude=" + String(p.lat / 100.0f, 2) +
                              "&longitude=" + String(p.lon / 100.0f, 2))) return false;
  int status = http.GET();
  bool ok = status == 200 && parseWeather(http.getString(), w);
  http.end();
  if (!ok) { Serial.printf("Weather -> HTTP %d\n", status); return false; }
  w.fetchedAt = millis();
  weather = w;
  Serial.printf("Weather in %s: %.1f%s%s\n", p.name, w.degrees, w.rain ? ", rain" : "", w.snow ? ", snow" : "");
  return true;
}

// "+3\u00b0"; "--\u00b0" when it is old, missing or of another city.
static bool weatherFresh(const Weather &w) { return w.valid && w.place == currentPlace() && millis() - w.fetchedAt < WEATHER_STALE_MS; }
static String weatherText(const Weather &w) {
  if (!weatherFresh(w)) return "--\u00b0";
  long t = lroundf(w.degrees);
  return (t > 0 ? "+" : "") + String(t) + "\u00b0";
}
