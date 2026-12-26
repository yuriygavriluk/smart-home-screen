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

static Reading fakeDeye(float volts, float hz, int soc, long ageSeconds) {
  Reading r;
  r.valid = true;
  r.gridVoltage = volts;
  r.gridFrequency = hz;
  r.soc = soc;
  r.collected = time(nullptr) - ageSeconds;
  return r;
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
  const char *names[] = {"on_heating", "off_idle", "full_cold", "stale", "errors"};
  for (int i = 0; i < 5; i++) {
    home = HomeState();
    if (i == 0) { home.deye = fakeDeye(232.8, 50, 84, 60); home.climate = fakeClimate("", "2150", "2200", "1", "0", "1"); }
    if (i == 1) { home.deye = fakeDeye(0, 0, 23, 200); home.climate = fakeClimate("ns1:", "2230", "2100", "0", "0", "1"); }
    if (i == 2) { home.deye = fakeDeye(228, 50, 100, 60); home.climate = fakeClimate("", "-1050", "500", "0", "1", "1"); }
    if (i == 3) { home.deye = fakeDeye(231, 50, 3, 7200); home.climate = fakeClimate("", "5000", "2100", "0", "0", "0"); }
    if (i == 4) { home.deyeError = "No internet on home-network_plus"; home.climateError = "Salus login failed"; }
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
