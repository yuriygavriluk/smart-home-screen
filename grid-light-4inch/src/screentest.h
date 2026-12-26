// Only in the "screentest" build, for checking the app from a PC (460800 baud):
//   tap X Y     same as touching the screen there
//   dump NAME   send the current screen
//   samples     draw and send the main screen with made-up values
#pragma once
#include <sys/time.h>

static void dumpCanvas(const char *name) {
  Serial.printf("\nSCREEN %s\n", name);
  for (int y = 0; y < 480; y++) {   // each row as count:colour pairs
    uint16_t color = canvas.readPixel(0, y);
    int run = 0;
    for (int x = 0; x < 480; x++) {
      uint16_t c = canvas.readPixel(x, y);
      if (c != color) { Serial.printf("%d:%x ", run, color); color = c; run = 0; }
      run++;
    }
    Serial.printf("%d:%x\n", run, color);
  }
  Serial.println("END");
}

// Deye reply in the shape Deye Cloud uses. `energy` holds the texts for power
// used now, energy used today, solar power and solar total; null leaves one out.
static Reading fakeDeye(const char *volts, const char *hz, const char *soc, long ageSeconds,
                        std::initializer_list<const char *> energy) {
  JsonDocument doc;
  doc["collectionTime"] = (long)time(nullptr) - ageSeconds;
  auto add = [&](const char *key, const char *value) {
    if (!value) return;
    JsonObject o = doc["dataList"].add<JsonObject>();
    o["key"] = key;
    o["value"] = value;
  };
  add("gridVoltageL1l2", volts);
  add("gridFrequency", hz);
  add("soc", soc);
  const char *keys[] = {"totalConsumptionPower", "dailyConsumption", "totalDcInputPower", "cumulativeProductionActive"};
  int i = 0;
  for (const char *v : energy) add(keys[i++], v);
  Reading r;
  parseReading(doc.as<JsonObject>(), r);
  return r;
}

static void check(const char *what, const String &got, const char *want) {
  Serial.printf("CHECK %s %s: got \"%s\", want \"%s\"\n", got == want ? "ok" : "FAILED", what, got.c_str(), want);
}
static void checkTexts() {
  check("watts", powerText(deyeNumber("106")), "106 W");
  check("zero", powerText(deyeNumber("0.00")), "0 W");
  check("below 1 kW", powerText(deyeNumber("999.4")), "999 W");
  check("rounds to 1 kW", powerText(deyeNumber("999.6")), "1.0 kW");
  check("kilowatts", powerText(deyeNumber("1240")), "1.2 kW");
  check("empty power", powerText(deyeNumber("")), "--");
  check("broken power", powerText(deyeNumber("12abc")), "--");
  check("nan power", powerText(deyeNumber("nan")), "--");
  check("energy", energyText(deyeNumber("4.50")), "4.5 kWh");
  check("below 10 kWh", energyText(deyeNumber("9.9")), "9.9 kWh");
  check("rounds to 10 kWh", energyText(deyeNumber("9.96")), "10 kWh");
  check("large energy", energyText(deyeNumber("12.60")), "13 kWh");
  // The widest values must leave a gap between the columns.
  int inner = 448 - 2 * PAD;
  check("home fits before solar", valueWidth("10.0 kW") + 10 <= SOLAR_X ? "yes" : "no", "yes");
  check("solar fits before today", SOLAR_X + valueWidth("10.0 kW") + 10 <= inner - valueWidth("105 kWh") ? "yes" : "no", "yes");
  Reading r = fakeDeye("231.5", "50", "64", 60, {"", "4.50"});
  check("grid still works without power", r.valid && r.gridVoltage > 231 ? "yes" : "no", "yes");
  check("other value kept", energyText(r.homeToday), "4.5 kWh");
}

// Thermostat reply in the shape the Salus cloud uses, with made-up values.
static Climate fakeClimate(const char *ns, const char *room, const char *target,
                           const char *heating, const char *off, const char *online) {
  String xml = "<?xml version=\"1.0\"?><ns1:reply xmlns:ns1=\"http://arrayent.com/zamapi/\">";
  const char *a[][2] = {{"desc", "Home name A84"}, {"A84", room}, {"A85", target},
                        {"A87", heating}, {"A88", ""}, {"A89", off}, {"online", online}};
  for (auto &kv : a)
    xml += String("<") + ns + "attrList><id>1</id><name>" + kv[0] + "</name>" +
           (*kv[1] ? String("<value>") + kv[1] + "</value>" : String("<value/>")) +
           "</" + ns + "attrList>";
  Climate c;
  bool ok = parseClimate(xml + "</ns1:reply>", c);
  Serial.printf("PARSE %d room %.2f target %.2f heat %d off %d online %d\n", ok, c.room, c.target, c.heating, c.off, c.online);
  c.fetchedAt = millis();
  return c;
}

static void sampleScreens() {
  wifiBusy = true;  // keep live data out
  timeval tv = {1798315758, 0};
  settimeofday(&tv, nullptr);
  checkTexts();
  const char *names[] = {"on_heating", "off_idle", "solar", "stale", "errors", "partial"};
  for (int i = 0; i < 6; i++) {
    home = HomeState();
    if (i == 0) { home.deye = fakeDeye("232.80", "50.00", "84", 60, {"106", "4.50", "0.00", "0.00"}); home.climate = fakeClimate("", "2150", "2200", "1", "0", "1"); }
    if (i == 1) { home.deye = fakeDeye("0.00", "0.00", "23", 200, {"1240", "12.60", "0.00", "0.00"}); home.climate = fakeClimate("ns1:", "2230", "2100", "0", "0", "1"); }
    if (i == 2) { home.deye = fakeDeye("228.00", "50.00", "100", 1140, {"10000", "105.00", "10000.00", "350.00"}); home.climate = fakeClimate("", "-1050", "500", "0", "1", "1"); }
    if (i == 3) { home.deye = fakeDeye("231.00", "50.00", "3", 7200, {"980", "9.90", "300.00", "350.00"}); home.climate = fakeClimate("", "5000", "2100", "0", "0", "0"); }
    if (i == 4) { home.deyeError = "No internet on home-network_plus"; home.climateError = "Salus login failed"; }
    if (i == 5) { home.deye = fakeDeye("231.00", "50.00", "50", 60, {nullptr, "3.20"}); home.climate = fakeClimate("", "2150", "2200", "0", "0", "1"); }
    renderHome();
    dumpCanvas(names[i]);
  }
  wifiBusy = false;
  refreshNow = true;
}

static bool ignoreFinger = true;

static void testCommands() {
  if (!Serial.available()) return;
  String cmd = Serial.readStringUntil('\n');
  int x, y;
  if (sscanf(cmd.c_str(), "tap %d %d", &x, &y) == 2) { handleTap(x, y); Serial.println("OK"); }
  else if (cmd.startsWith("dump ")) dumpCanvas(cmd.substring(5).c_str());
  else if (cmd == "samples") sampleScreens();
  else if (cmd == "finger") ignoreFinger = !ignoreFinger;  // real touches are ignored at first
  else if (cmd == "list") {
    for (int i = 0; i < networkCount; i++) Serial.printf("net %d %s\n", i, networks[i].ssid.c_str());
    Serial.println("OK");
  }
}
