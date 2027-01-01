// Air raid alerts from alerts.in.ua for the location (location.h). Needs a token (login
// "alerts_token"). The service allows 8-10 requests a minute; the board makes two,
// and most are answered with "nothing changed". It can be late, so it does not
// replace the official siren.
#pragma once

// GTS Root R4: the root of api.alerts.in.ua's HTTPS certificate (valid to 2036).
static const char ALERTS_ROOT_CA[] PROGMEM = R"(
-----BEGIN CERTIFICATE-----
MIICCTCCAY6gAwIBAgINAgPlwGjvYxqccpBQUjAKBggqhkjOPQQDAzBHMQswCQYD
VQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2VzIExMQzEUMBIG
A1UEAxMLR1RTIFJvb3QgUjQwHhcNMTYwNjIyMDAwMDAwWhcNMzYwNjIyMDAwMDAw
WjBHMQswCQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2Vz
IExMQzEUMBIGA1UEAxMLR1RTIFJvb3QgUjQwdjAQBgcqhkjOPQIBBgUrgQQAIgNi
AATzdHOnaItgrkO4NcWBMHtLSZ37wWHO5t5GvWvVYRg1rkDdc/eJkTBa6zzuhXyi
QHY7qca4R9gq55KRanPpsXI5nymfopjTX15YhmUPoYRlBtHci8nHc8iMai/lxKvR
HYqjQjBAMA4GA1UdDwEB/wQEAwIBhjAPBgNVHRMBAf8EBTADAQH/MB0GA1UdDgQW
BBSATNbrdP9JNqPV2Py1PsVq8JQdjDAKBggqhkjOPQQDAwNpADBmAjEA6ED/g94D
9J+uHXqnLrmvT/aDHQ4thQEd0dlq7A/Cr8deVl5c1RxYIigL9zC2L7F8AjEA8GE8
p/SgguMh1YQdc4acLa/KNJvxn7kjNuK8YAOdgLOaVsjh4rsUecrNIdSUtUlD
-----END CERTIFICATE-----
)";
static const char *ALERTS_URL = "https://api.alerts.in.ua/v1/alerts/active.json";
static const uint32_t ALERTS_POLL_MS = 30000, ALERTS_REFUSED_MS = 600000, ALERTS_STALE_MS = 180000;

// ---------- Alerts ----------
enum class Danger : uint8_t { None, Possible, Alert };  // the service's levels: none, yellow, red
struct AlertState {
  bool     valid = false;
  uint32_t fetchedAt = 0;
  int      place = -1;
  Danger   level = Danger::None;
  time_t   since = 0;
  String   kind, threats;        // for example "Air raid alert", "drones, cruise missiles"
  String   nearRed, nearYellow;  // other places of the region
};
static AlertState alertState;
static String alertError;
static uint32_t alertRetryMs = ALERTS_POLL_MS;

// "2026-12-28T19:21:18.934Z" as Unix time; 0 when it cannot be read.
static time_t utcTime(const char *s) {
  int y, m, d, h, min, sec;
  if (sscanf(s, "%d-%d-%dT%d:%d:%d", &y, &m, &d, &h, &min, &sec) != 6) return 0;
  if (m <= 2) { y--; m += 12; }
  long days = 365L * y + y / 4 - y / 100 + y / 400 + (153 * (m - 3) + 2) / 5 + d - 719469;
  return (time_t)days * 86400 + h * 3600L + min * 60 + sec;
}

static const char *kindText(const String &type) {
  return type == "artillery_shelling" ? "Shelling" : type == "urban_fights" ? "Street fighting"
       : type == "chemical" ? "Chemical alert" : type == "nuclear" ? "Radiation alert" : "Air raid alert";
}
static const char *threatText(const String &type) {
  static const char *names[][2] = {
      {"tactic_aircraft_activity", "fighter jets"}, {"strategic_aircraft_activity", "bombers"},
      {"mig31k_departure", "MiG-31K in the air"}, {"ballistic_missiles", "ballistic missiles"},
      {"cruise_missiles", "cruise missiles"}, {"unspecified_missiles", "missiles"}, {"drones", "drones"},
      {"guided_aerial_bombs", "guided bombs"}, {"air_defense", "air defence at work"}};
  for (auto &n : names) if (type == n[0]) return n[1];
  return "";
}

static void addToList(String &list, const String &item) {
  if (item.isEmpty() || (", " + list + ", ").indexOf(", " + item + ", ") >= 0) return;
  list += (list.length() ? ", " : "") + item;
}

// Whether an alert for the place `uid` holds for this city too. A city has two
// numbers: its community's, and that plus 5000.
static bool covers(int uid, const Place &p) {
  return uid == p.uid || uid == p.uid + 5000 || (p.district && (uid == p.district || uid == p.region));
}

static void parseAlerts(JsonArrayConst alerts, int place, AlertState &s) {
  const Place &p = PLACES[place];
  s = AlertState();
  s.valid = true;
  s.place = place;
  for (JsonObjectConst a : alerts) {
    int uid = atoi(a["location_uid"] | "0");
    Danger level = a["alert_level"] == "yellow" ? Danger::Possible : Danger::Alert;
    if (covers(uid, p)) {
      time_t since = utcTime(a["started_at"] | "");
      if (level > s.level) { s.level = level; s.since = since; s.kind = ""; }
      if (level == s.level) {
        if (since && (!s.since || since < s.since)) s.since = since;
        addToList(s.kind, level == Danger::Possible ? "Possible threat" : kindText(a["alert_type"] | ""));
      }
      for (JsonObjectConst t : a["threats"].as<JsonArrayConst>()) addToList(s.threats, threatText(t["threat_type"] | ""));
    } else if (a["location_oblast"] == regionInReplies(p.region)) {
      if (a["location_type"] == "hromada") {  // a city's community repeats the city
        bool repeated = false;
        for (JsonObjectConst b : alerts) repeated |= atoi(b["location_uid"] | "0") == uid + 5000;
        if (repeated) continue;
      }
      String name = a["location_title_en"] | "";
      name.replace(" terytorialna hromada", " community");
      name.replace(" raion", " district");
      name.replace(" city", "");
      name.replace(" Oblast", " region");
      addToList(level == Danger::Possible ? s.nearYellow : s.nearRed, name);
    }
  }
}

// Big replies go to the large outer memory.
struct OuterMemory : ArduinoJson::Allocator {
  void *allocate(size_t n) override { return ps_malloc(n); }
  void deallocate(void *p) override { free(p); }
  void *reallocate(void *p, size_t n) override { return ps_realloc(p, n); }
};

static bool updateAlerts() {
  static String changedAt;  // the service's own time stamp of the last reply
  alertRetryMs = ALERTS_POLL_MS;
  if (WiFi.status() != WL_CONNECTED) { alertError = "Wi-Fi not connected"; return false; }
  const String token = login("alerts_token");
  if (token.isEmpty()) { alertError = "No alerts.in.ua token on the board"; return false; }
  const int place = currentPlace();
  WiFiClientSecure client;
  client.setCACert(ALERTS_ROOT_CA);
  HTTPClient http;
  http.setTimeout(10000);
  if (!http.begin(client, ALERTS_URL)) { alertError = "alerts.in.ua unreachable"; return false; }
  http.addHeader("Authorization", "Bearer " + token);
  if (alertState.valid && alertState.place == place && changedAt.length()) http.addHeader("If-Modified-Since", changedAt);
  const char *wanted[] = {"Last-Modified"};
  http.collectHeaders(wanted, 1);
  int status = http.GET();
  if (status == 304) {
    http.end();
    alertState.fetchedAt = millis();
    alertError = "";
    return true;
  }
  String reply = http.getString(), stamp = http.header("Last-Modified");
  http.end();
  static OuterMemory outer;
  JsonDocument doc(&outer), filter;
  JsonObject f = filter["alerts"].add<JsonObject>();
  for (const char *key : {"location_uid", "location_type", "location_title_en", "location_oblast", "started_at", "alert_type", "alert_level"}) f[key] = true;
  f["threats"][0]["threat_type"] = true;
  // A reply that was cut off fails here too: it must never read as "no alert".
  if (status != 200 || deserializeJson(doc, reply, DeserializationOption::Filter(filter)) || !doc["alerts"].is<JsonArray>()) {
    Serial.printf("alerts.in.ua -> HTTP %d, %u bytes\n", status, reply.length());
    alertError = status <= 0 ? "alerts.in.ua unreachable" : status == 401 ? "alerts.in.ua does not accept the token"
               : status == 403 ? "alerts.in.ua refuses this network" : status == 429 ? "Too many requests to alerts.in.ua" : "alerts.in.ua error";
    if (status == 401 || status == 403) alertRetryMs = ALERTS_REFUSED_MS;
    if (status == 429) alertRetryMs = 4 * ALERTS_POLL_MS;
    return false;
  }
  parseAlerts(doc["alerts"], place, alertState);
  alertState.fetchedAt = millis();
  changedAt = stamp;
  alertError = "";
  Serial.printf("Alerts for %s: level %d%s%s, %u in the country\n", PLACES[place].name, (int)alertState.level,
                alertState.kind.length() ? ", " : "", alertState.kind.c_str(), (unsigned)doc["alerts"].size());
  return true;
}
