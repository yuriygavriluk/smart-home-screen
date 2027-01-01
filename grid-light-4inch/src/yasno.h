// Outage schedule from Yasno's public service (no login). The address is set in the
// logins: region, company and city as Yasno's numbers, found with
//   .../addresses/v2/cities?regionId=3&dsoId=301&query=NAME
// and the names of the street and the house exactly as Yasno writes them, from
//   .../addresses/v2/streets?regionId=3&dsoId=301&cityId=..&query=NAME
//   .../addresses/v2/houses?regionId=3&dsoId=301&cityId=..&streetId=..&query=NUMBER
// A house can have two power inputs with different groups; compare with real cuts.
// Two sources: the published plan for today and tomorrow, and a usual week. A
// day the usual week leaves empty means "not known": such days had power cuts.
#pragma once

// GlobalSign Root R46: the root of app.yasno.ua's HTTPS certificate (valid to 2046).
static const char YASNO_ROOT_CA[] PROGMEM = R"(
-----BEGIN CERTIFICATE-----
MIIFWjCCA0KgAwIBAgISEdK7udcjGJ5AXwqdLdDfJWfRMA0GCSqGSIb3DQEBDAUA
MEYxCzAJBgNVBAYTAkJFMRkwFwYDVQQKExBHbG9iYWxTaWduIG52LXNhMRwwGgYD
VQQDExNHbG9iYWxTaWduIFJvb3QgUjQ2MB4XDTE5MDMyMDAwMDAwMFoXDTQ2MDMy
MDAwMDAwMFowRjELMAkGA1UEBhMCQkUxGTAXBgNVBAoTEEdsb2JhbFNpZ24gbnYt
c2ExHDAaBgNVBAMTE0dsb2JhbFNpZ24gUm9vdCBSNDYwggIiMA0GCSqGSIb3DQEB
AQUAA4ICDwAwggIKAoICAQCsrHQy6LNl5brtQyYdpokNRbopiLKkHWPd08EsCVeJ
OaFV6Wc0dwxu5FUdUiXSE2te4R2pt32JMl8Nnp8semNgQB+msLZ4j5lUlghYruQG
vGIFAha/r6gjA7aUD7xubMLL1aa7DOn2wQL7Id5m3RerdELv8HQvJfTqa1VbkNud
316HCkD7rRlr+/fKYIje2sGP1q7Vf9Q8g+7XFkyDRTNrJ9CG0Bwta/OrffGFqfUo
0q3v84RLHIf8E6M6cqJaESvWJ3En7YEtbWaBkoe0G1h6zD8K+kZPTXhc+CtI4wSE
y132tGqzZfxCnlEmIyDLPRT5ge1lFgBPGmSXZgjPjHvjK8Cd+RTyG/FWaha/LIWF
zXg4mutCagI0GIMXTpRW+LaCtfOW3T3zvn8gdz57GSNrLNRyc0NXfeD412lPFzYE
+cCQYDdF3uYM2HSNrpyibXRdQr4G9dlkbgIQrImwTDsHTUB+JMWKmIJ5jqSngiCN
I/onccnfxkF0oE32kRbcRoxfKWMxWXEM2G/CtjJ9++ZdU6Z+Ffy7dXxd7Pj2Fxzs
x2sZy/N78CsHpdlseVR2bJ0cpm4O6XkMqCNqo98bMDGfsVR7/mrLZqrcZdCinkqa
ByFrgY/bxFn63iLABJzjqls2k+g9vXqhnQt2sQvHnf3PmKgGwvgqo6GDoLclcqUC
4wIDAQABo0IwQDAOBgNVHQ8BAf8EBAMCAYYwDwYDVR0TAQH/BAUwAwEB/zAdBgNV
HQ4EFgQUA1yrc4GHqMywptWU4jaWSf8FmSwwDQYJKoZIhvcNAQEMBQADggIBAHx4
7PYCLLtbfpIrXTncvtgdokIzTfnvpCo7RGkerNlFo048p9gkUbJUHJNOxO97k4Vg
JuoJSOD1u8fpaNK7ajFxzHmuEajwmf3lH7wvqMxX63bEIaZHU1VNaL8FpO7XJqti
2kM3S+LGteWygxk6x9PbTZ4IevPuzz5i+6zoYMzRx6Fcg0XERczzF2sUyQQCPtIk
pnnpHs6i58FZFZ8d4kuaPp92CC1r2LpXFNqD6v6MVenQTqnMdzGxRBF6XLE+0xRF
FRhiJBPSy03OXIPBNvIQtQ6IbbjhVp+J3pZmOUdkLG5NrmJ7v2B0GbhWrJKsFjLt
rWhV/pi60zTe9Mlhww6G9kuEYO4Ne7UyWHmRVSyBQ7N0H3qqJZ4d16GLuc1CLgSk
ZoNNiTW2bKg2SnkheCLQQrzRQDGQob4Ez8pn7fXwgNNgyYMqIgXQBztSvwyeqiv5
u+YfjyW6hY0XHgL+XVAEV8/+LbzvXMAaq7afJMbfc2hIkCwU9D9SGuTSyxTDYWnP
4vkYxboznxSjBF25cfe1lNj2M8FawTSLfJvdkzrnE6JwYZ+vj+vYxXX4M2bUdGc6
N3ec592kD3ZDZopD8p/7DEJ4Y9HiD2971KE9dJeFt0g5QdYg/NA6s/rob8SKunE3
vouXsXgxT7PntgMTzlSdriVZzH81Xwj3QEUxeCp6
-----END CERTIFICATE-----
)";
static const char *YASNO_API = "https://app.yasno.ua/api/blackout-service/public/shutdowns";
static const uint32_t YASNO_POLL_MS = 300000, YASNO_RETRY_MS = 60000, YASNO_DAILY_MS = 6 * 3600000UL;
static const uint32_t YASNO_STALE_MS = 3600000;
// For a board in Dnipro that has neither its address nor a group yet. Can be changed on the screen.
static const char *DNIPRO_GROUP = "15.1";

// ---------- Schedule ----------
// Power cuts of one day, in minutes from midnight. Neighbours are joined.
struct DayCuts {
  uint8_t count = 0;
  struct { uint16_t from, to; } cut[10];
  void add(int from, int to) {
    if (from >= to) return;
    if (count && cut[count - 1].to >= from) cut[count - 1].to = max<int>(cut[count - 1].to, to);
    else if (count < 10) cut[count++] = {(uint16_t)from, (uint16_t)to};
  }
};
enum class DayKind : uint8_t { Unknown, Plan, Usual, Emergency };
struct PlannedDay { char date[11] = ""; DayKind kind = DayKind::Unknown; DayCuts cuts; };
struct Schedule {
  bool valid = false;
  uint32_t fetchedAt = 0;
  PlannedDay planned[2];  // as published: today and tomorrow
  DayCuts week[7];        // the usual week, Monday first
  String group;           // empty: to be chosen on the screen, out of `groups`
  String groups;          // "1.1,1.2,..."
  bool byHand = false;    // Yasno does not know the address: the group can be changed by hand
};
static Schedule schedule;
static String scheduleError, yasnoGroup;

static DayCuts parseSlots(JsonArrayConst slots) {
  DayCuts d;
  for (JsonObjectConst s : slots)
    if (strcmp(s["type"] | "NotPlanned", "NotPlanned")) d.add(s["start"] | 0, s["end"] | 0);
  return d;
}

static void parsePlanned(JsonObjectConst group, Schedule &s) {
  const char *keys[] = {"today", "tomorrow"};
  for (int i = 0; i < 2; i++) {
    JsonObjectConst day = group[keys[i]];
    PlannedDay p;
    strlcpy(p.date, day["date"] | "", sizeof p.date);
    p.cuts = parseSlots(day["slots"]);
    String status = day["status"] | "";
    if (status == "EmergencyShutdowns") p.kind = DayKind::Emergency;
    else if (status == "NoOutages") p.kind = DayKind::Plan;
    else if (status == "ScheduleApplies" && day["slots"].size()) p.kind = DayKind::Plan;
    else if (p.cuts.count) p.kind = DayKind::Usual;  // not confirmed yet
    s.planned[i] = p;
  }
}

static void parseWeek(JsonObjectConst group, Schedule &s) {
  for (int i = 0; i < 7; i++) s.week[i] = parseSlots(group["slots"][String(i)]);
}

// ---------- What to tell ----------
enum class Grid { Unknown, Off, On };
struct Outlook { String label, value, source; };

// Local midnight `days` after the day of `t`, plus some minutes.
static time_t localTime(time_t t, int days, int minutes = 0) {
  struct tm d;
  localtime_r(&t, &d);
  d.tm_mday += days;
  d.tm_hour = d.tm_sec = 0;
  d.tm_min = minutes;
  d.tm_isdst = -1;
  return mktime(&d);
}
static String clockText(time_t t) {
  char s[8];
  struct tm d;
  localtime_r(&t, &d);
  strftime(s, sizeof s, "%H:%M", &d);
  return s;
}

// The cuts of a day counted from today: the published plan first, then the usual week.
static DayKind cutsOfDay(const Schedule &s, time_t now, int day, DayCuts &cuts) {
  time_t midnight = localTime(now, day);
  struct tm t;
  localtime_r(&midnight, &t);
  char date[11];
  strftime(date, sizeof date, "%Y-%m-%d", &t);
  DayKind kind = DayKind::Unknown;
  cuts = DayCuts();
  for (const PlannedDay &p : s.planned)
    if (!strcmp(p.date, date)) { kind = p.kind; cuts = p.cuts; }
  if (kind == DayKind::Unknown) {
    cuts = s.week[(t.tm_wday + 6) % 7];
    if (cuts.count) kind = DayKind::Usual;
  }
  if (kind == DayKind::Emergency) cuts = DayCuts();
  return kind;
}

static Outlook outlook(const Schedule &s, time_t now, Grid grid) {
  if (s.groups.length() && s.group.isEmpty()) return {"Power cuts", "Choose group", "tap here, needed once"};
  static const int DAYS = 3;
  struct Cut { time_t from, to; bool usual, open; } cuts[DAYS * 10];
  DayKind kinds[DAYS];
  int n = 0;
  // Today and the next two days.
  for (int d = 0; d < DAYS; d++) {
    time_t midnight = localTime(now, d);
    DayCuts today;
    kinds[d] = cutsOfDay(s, now, d, today);
    bool usual = kinds[d] == DayKind::Usual;
    if (n && cuts[n - 1].to == midnight) cuts[n - 1].open = kinds[d] == DayKind::Unknown || kinds[d] == DayKind::Emergency;
    for (int i = 0; i < today.count; i++) {
      time_t from = localTime(now, d, today.cut[i].from), to = localTime(now, d, today.cut[i].to);
      if (n && cuts[n - 1].to == from) { cuts[n - 1].to = to; cuts[n - 1].usual |= usual; }  // over midnight
      else cuts[n++] = {from, to, usual, false};
    }
  }
  if (n && cuts[n - 1].to == localTime(now, DAYS)) cuts[n - 1].open = true;

  const Cut *next = nullptr, *ended = nullptr;
  for (int i = 0; i < n; i++) {
    if (cuts[i].to <= now) ended = &cuts[i];
    else if (!next) next = &cuts[i];
  }
  bool inCut = next && next->from <= now;
  auto source = [](const Cut *c) { return String(c->usual ? "usual schedule" : "Yasno plan"); };
  auto at = [](const Cut *c, time_t t) { return (c->usual ? "~" : "") + clockText(t); };

  if (kinds[0] == DayKind::Emergency && !inCut)
    return {grid == Grid::Off ? "Light expected" : "Power cuts", grid == Grid::Off ? "Time not known" : "Emergency cuts", "no schedule"};
  if (grid == Grid::Off) {
    // Cuts often begin a little before their time.
    if (inCut || (next && next->from - now <= 3600))
      return {"Light expected", (next->open ? "After " : "At ") + at(next, next->to), source(next)};
    if (ended && now - ended->to <= 3 * 3600)
      return {"Light is late", "Due at " + at(ended, ended->to), source(ended)};
    if (kinds[0] == DayKind::Unknown) return {"Light expected", "Time not known", "no schedule yet"};
    return {"Light expected", "Time not known", "cut not in schedule"};
  }
  if (inCut) return {"Power cut planned", "Now, until " + at(next, next->to), source(next)};
  if (next) {
    int days = 0;
    while (next->from >= localTime(now, days + 1)) days++;
    if (days < 2 || kinds[1] != DayKind::Unknown)
      return {days == 0 ? "Next power cut" : days == 1 ? "Power cut tomorrow" : "Cut in two days",
              at(next, next->from) + " - " + clockText(next->to), source(next)};
  }
  if (kinds[0] == DayKind::Plan) return {"Power cuts", ended ? "No more today" : "None today", "Yasno plan"};
  return {"Power cuts", "No schedule", "Yasno has not published it"};
}

// ---------- Requests ----------
// Returns the HTTP status; 200 only with a complete reply in `doc`.
static int yasnoGet(const String &path, JsonDocument &doc, const JsonDocument &filter) {
  WiFiClientSecure client;
  client.setCACert(YASNO_ROOT_CA);
  HTTPClient http;
  http.setTimeout(20000);
  if (!http.begin(client, YASNO_API + path)) return -1;
  int status = http.GET();
  String reply = http.getString();
  http.end();
  if (status == 200 && deserializeJson(doc, reply, DeserializationOption::Filter(filter))) status = -2;  // cut off
  if (status != 200) Serial.printf("Yasno -> HTTP %d, %u bytes\n", status, reply.length());
  return status;
}
// What went wrong, for the screen. A schedule that is merely not published is no error.
static String yasnoProblem(int status) {
  if (status == -2) return "Yasno's reply was cut off";
  if (status <= 0) return "Yasno unreachable";
  return (status >= 500 ? "Yasno is down, error " : "Yasno refused, error ") + String(status);
}

static String urlText(const String &s) {
  String u;
  char h[4];
  for (unsigned char c : s) {
    if (isalnum(c)) { u += (char)c; continue; }
    snprintf(h, sizeof h, "%%%02X", c);
    u += h;
  }
  return u;
}

// The group is kept in the board's memory: Yasno gives its houses new numbers now and
// then, and then no longer knows the old one.
static volatile bool groupChosen = false;  // on the screen, by hand
static String savedGroup() {
  Preferences p;
  String g;
  if (p.begin("yasno", true) && p.isKey("group")) g = p.getString("group");
  p.end();
  return g;
}
static void saveGroup(const String &g) {
  if (g == savedGroup()) return;
  Preferences p;
  if (!p.begin("yasno", false) || p.putString("group", g) != g.length()) Serial.println("Yasno group not saved");
  p.end();
}

// The number Yasno has now for a name, exactly as Yasno writes it. Returns the HTTP
// status, 404 when it is not in the list.
static int yasnoId(const String &list, const String &name, String &id) {
  JsonDocument doc, all;
  all.set(true);
  int status = yasnoGet("/addresses/v2/" + list + "&query=" + urlText(name), doc, all);
  if (status != 200) return status;
  for (JsonObjectConst o : doc.as<JsonArrayConst>()) {
    if (name != (o["value"] | "") || !o["id"].is<long>()) continue;
    id = String(o["id"].as<long>());
    return 200;
  }
  return 404;
}

// Asks for the group of the address. It is looked up by name each time: Yasno numbers
// streets and houses anew now and then, and an old number may then mean another street.
// Returns the HTTP status; 404 when Yasno does not know the address, or it is not set.
static int askGroup(const String &area) {
  const String street = login("yasno_str_name"), house = login("yasno_house_nm");
  if (street.isEmpty() || house.isEmpty()) return 404;
  const String city = area + "&cityId=" + login("yasno_city");
  String streetId, houseId;
  int status = yasnoId("streets?" + city, street, streetId);
  if (status == 200) status = yasnoId("houses?" + city + "&streetId=" + streetId, house, houseId);
  if (status != 200) return status;
  JsonDocument doc, all;
  all.set(true);
  status = yasnoGet("/addresses/v2/group?" + city + "&streetId=" + streetId + "&houseId=" + houseId, doc, all);
  if (status != 200) return status;
  if (!doc["group"].is<int>()) return 404;  // the address has no group
  yasnoGroup = String(doc["group"].as<int>()) + "." + (doc["subgroup"] | 1);
  saveGroup(yasnoGroup);
  return 200;
}

static bool updateSchedule() {
  static uint32_t groupAt = 0, weekAt = 0;
  static bool asked = false, known = false;  // known: Yasno knows the address
  static String weekOf;  // the group of the usual week
  if (WiFi.status() != WL_CONNECTED) { scheduleError = "Wi-Fi not connected"; return false; }
  const String region = login("yasno_region"), dso = login("yasno_dso");
  if (region.isEmpty() || dso.isEmpty()) { scheduleError = "address not set up"; return false; }
  const String area = "regionId=" + region + "&dsoId=" + dso;
  if (yasnoGroup.isEmpty()) yasnoGroup = savedGroup();
  if (!asked || millis() - groupAt > YASNO_DAILY_MS) {  // Yasno may move a house to another group
    int status = askGroup(area);
    asked = status == 200 || status == 404;
    known = status == 200;
    groupAt = millis();
    if (!asked && yasnoGroup.isEmpty()) { scheduleError = yasnoProblem(status); return false; }
    if (yasnoGroup.isEmpty() && region == "3" && dso == "301") yasnoGroup = DNIPRO_GROUP;
  }
  Schedule s = schedule;
  JsonDocument doc, filter;
  filter["*"]["updatedOn"] = true;  // for the list of groups
  if (yasnoGroup.length()) filter[yasnoGroup] = true;
  int status = yasnoGet("/regions/" + region + "/dsos/" + dso + "/planned-outages", doc, filter);
  if (status != 200) { scheduleError = yasnoProblem(status); return false; }
  s.byHand = !known;
  s.group = yasnoGroup;
  s.groups = "";
  for (JsonPairConst g : doc.as<JsonObjectConst>()) s.groups += String(g.key().c_str()) + ",";
  // Without this group in the reply nothing is planned for it: no information, not an error.
  parsePlanned(doc[yasnoGroup], s);
  if (weekOf != yasnoGroup) for (DayCuts &d : s.week) d = DayCuts();
  if (yasnoGroup.length() && (weekOf != yasnoGroup || millis() - weekAt > YASNO_DAILY_MS)) {
    JsonDocument week, only;
    only["*"]["dsos"]["*"]["groups"][yasnoGroup] = true;
    if (yasnoGet("/probable-outages?" + area, week, only) == 200) {
      parseWeek(week[region]["dsos"][dso]["groups"][yasnoGroup], s);
      weekOf = yasnoGroup;
      weekAt = millis();
    }  // otherwise the published plan still helps
  }
  s.valid = true;
  s.fetchedAt = millis();
  schedule = s;
  scheduleError = "";
  Serial.printf("Yasno group %s: today %d (%d cuts), tomorrow %d (%d cuts), usual week %d %d %d %d %d %d %d\n", yasnoGroup.c_str(),
                (int)s.planned[0].kind, s.planned[0].cuts.count, (int)s.planned[1].kind, s.planned[1].cuts.count,
                s.week[0].count, s.week[1].count, s.week[2].count, s.week[3].count, s.week[4].count, s.week[5].count, s.week[6].count);
  return true;
}
