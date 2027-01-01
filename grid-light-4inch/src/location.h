// Where the home is: one city for everything that needs it (weather, air raid
// alerts). Chosen in Settings; otherwise guessed from the internet address, and
// Dnipro when that is not possible. The page to choose it: location_page.h.
#pragma once
#include "places.h"

static const uint32_t PLACE_RETRY_MS = 600000, PLACE_AGAIN_MS = 6 * 3600000UL;
static const int PLACE_COUNT = sizeof PLACES / sizeof PLACES[0];
static volatile int chosenPlace = -1;  // picked by hand; -1 = automatic
static volatile int foundPlace = -1;   // where the internet address seems to be
static volatile bool placeChanged = false;  // ask for everything that depends on it

static String lettersOf(const String &s) {
  String l;
  for (char c : s) if (isalpha(c)) l += (char)tolower(c);
  return l;
}
// Consonants only: "Zaporizhzhya", "Kiev" and "Odessa" are found too.
static String soundOf(const String &s) {
  String k;
  for (char c : lettersOf(s))
    if (!strchr("aeiouy", c) && (k.isEmpty() || k[k.length() - 1] != c)) k += c;
  return k;
}
// The place with this name, or -1.
static int placeNamed(const String &name) {
  const String letters = lettersOf(name), sound = soundOf(name);
  if (letters == "dnipropetrovsk") return placeNamed("Dnipro");
  int similar = -1, count = 0;
  for (int i = 0; i < PLACE_COUNT; i++) {
    if (lettersOf(PLACES[i].name) == letters) return i;
    if (sound.length() && soundOf(PLACES[i].name) == sound) { similar = i; count++; }
  }
  return count == 1 ? similar : -1;
}

static int currentPlace() {
  static const int home = placeNamed("Dnipro");
  int chosen = chosenPlace, found = foundPlace;
  return chosen >= 0 ? chosen : found >= 0 ? found : home;
}

// Kept under "alerts": version 1.4.0 had it for the alerts only.
static void loadPlace() {
  Preferences p;
  int uid = 0;
  if (p.begin("alerts", true)) { uid = p.getInt("city", 0); p.end(); }
  chosenPlace = -1;
  for (int i = 0; i < PLACE_COUNT; i++) if (uid && PLACES[i].uid == uid) chosenPlace = i;
}
static void savePlace(int place) {
  Preferences p;
  if (!p.begin("alerts", false) || !p.putInt("city", place < 0 ? 0 : PLACES[place].uid)) Serial.println("Location not saved");
  p.end();
}

// Asks where the board's internet address is. Only a guess: it may be the city of
// the internet provider. False when there was no answer.
static bool findPlace() {
  if (WiFi.status() != WL_CONNECTED) return false;
  HTTPClient http;
  http.setTimeout(10000);
  if (!http.begin("http://ip-api.com/json/?fields=status,countryCode,city")) return false;
  int status = http.GET();
  JsonDocument doc;
  bool ok = status == 200 && !deserializeJson(doc, http.getString()) && doc["status"] == "success";
  http.end();
  if (!ok) { Serial.printf("Place not found: HTTP %d\n", status); return false; }
  foundPlace = doc["countryCode"] == "UA" ? placeNamed(doc["city"] | "") : -1;
  Serial.printf("Place by internet address: %s\n", foundPlace >= 0 ? PLACES[foundPlace].name : "not in the list");
  return true;
}

