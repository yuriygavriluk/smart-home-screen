// Runs the program on a PC: the checks of screentest.h, and how it behaves when the
// services fail, which cannot be tried on the board. Started by run.py.
#include "main.cpp"

static std::string groupReply = "{\"group\":15,\"subgroup\":1}";
static std::string houseId = "111", streetsReply = "[{\"id\":7,\"value\":\"Long Street\"},{\"id\":8,\"value\":\"\xD0\x90 Street\"}]";
static int groupStatus = 200, plannedStatus = 200, weatherStatus = 200;
static std::string hourly;
static std::string plannedReply, updateReply, firmware(5000, 'x');
static const char *NOT_FOUND = "{\"status\":404,\"code\":\"EntryNotFound\"}";

static std::string planned(const char *groups) {
  std::string s = "{";
  for (std::string g = groups; g.size(); g = g.size() > 5 ? g.substr(5) : "")
    s += (s.size() > 1 ? "," : "") + ("\"" + g.substr(0, 4) + "\":{\"today\":{\"slots\":[{\"start\":780,\"end\":1200,\"type\":\"Definite\"}],\"date\":\"2026-12-26T00:00:00+02:00\",\"status\":\"ScheduleApplies\"},\"updatedOn\":\"x\"}");
  return s + "}";
}
// A lamp at 192.168.0.77, answering as the real one (firmware 2.11).
static std::string lampIs = "off", lampKey = "k1", lampRefuses, lampHost = "http://192.168.0.77/";
static bool lampHears = true, lampDims = true;
static int lampBright = 100, lampDimmed = 0;  // and how often it was set
static Reply lampAnswer(const std::string &url) {
  const std::string ok = "\"code\":1000}";
  if (!lampHears || url.find(lampHost)) return {};
  if (url.find("/login") != std::string::npos) return pcBody.size() == 60 ? Reply{200, "{\"authentication_token\":\"" + lampKey + "\",\"challenge-response\":\"r\"," + ok} : Reply{400};
  if (pcToken != lampKey) return {401, "Invalid Token"};
  if (url.find("/verify") != std::string::npos) return {200, pcBody == "{\"challenge-response\":\"r\"}" ? "{" + ok : "{\"code\":1103}"};
  if (url.find("/led/out/brightness") != std::string::npos) {
    if (pcBody.empty()) return {200, "{\"value\":" + std::to_string(lampBright) + ",\"mode\":\"enabled\"," + ok};
    const std::string start = "{\"mode\":\"enabled\",\"type\":\"A\",\"value\":";
    if (pcBody.find(start) || !lampDims) return {200, "{\"code\":1104}"};
    lampBright = atoi(pcBody.c_str() + start.size());
    lampDimmed++;
    return {200, "{" + ok};
  }
  if (url.find("/led/mode") == std::string::npos) return {404};
  if (pcBody.empty()) return {200, "{\"mode\":\"" + lampIs + "\",\"detect_mode\":0," + ok};
  std::string m = pcBody.substr(9, pcBody.size() - 11);
  if (m == lampRefuses) return {200, "{\"code\":1104}"};
  lampIs = m;
  return {200, "{" + ok};
}
// A thermostat in the Salus cloud.
static std::map<std::string, std::string> salusHas;
static std::string salusSent;      // the last change asked for
static int salusSets = 0;
static bool salusTakes = true, salusComplains = false;
static Reply salusAnswer(const std::string &url) {
  auto has = [&](const char *s) { return url.find(s) != std::string::npos; };
  if (has("/sessions")) return {200, "{\"securityToken\":\"t\",\"userId\":1}"};
  if (has("getDeviceList")) return {200, "<r><devList><devId>7</devId></devList></r>"};
  if (has("setMultiDeviceAttributes2")) {
    salusSets++;
    salusSent = pcBody.substr(0, pcBody.find("&secToken"));
    for (int i = 1; salusTakes; i++) {
      auto part = [&](const std::string &key) { size_t at = salusSent.find("&" + key + std::to_string(i) + "="); if (at == std::string::npos) return std::string(); at += key.size() + 3; return salusSent.substr(at, salusSent.find('&', at) - at); };
      if (part("name").empty()) break;
      salusHas[part("name")] = part("value");
    }
    if (salusComplains) return {500, "<r><errorCode>1</errorCode></r>"};
    return {200, "<r><retCode>0</retCode></r>"};
  }
  std::string s;
  for (auto &a : salusHas) s += "<attrList><name>" + a.first + "</name><value>" + a.second + "</value></attrList>";
  return {200, "<r>" + s + "</r>"};
}
static Reply historyReply;
static std::string historyBody;
static Reply answer(const std::string &url) {
  if (url.find("arrayent") != std::string::npos) return salusAnswer(url);
  if (url.find("/device/history") != std::string::npos) { historyBody = pcBody; return historyReply; }
  if (url.find("/xled/") != std::string::npos) return lampAnswer(url);
  auto has = [&](const char *s) { return url.find(s) != std::string::npos; };
  if (has("/v2/streets")) return {groupStatus, streetsReply};
  if (has("/v2/houses")) return {200, has("streetId=8") || has("streetId=9") ? "[{\"id\":776,\"value\":\"12 in 2\"},{\"id\":" + houseId + ",\"value\":\"12 in 1\"}]" : std::string("[]")};
  if (has("/v2/group")) return has(("houseId=" + houseId).c_str()) ? Reply{groupStatus, groupReply} : Reply{404, NOT_FOUND};
  if (has("planned-outages")) return {plannedStatus, plannedReply};
  if (has("probable-outages")) return {200, "{}"};
  if (has("open-meteo")) return {weatherStatus, "{\"current\":{\"time\":\"x\",\"temperature_2m\":-3.6}" + hourly + "}"};
  if (has("update.json")) return {200, updateReply};
  if (has("firmware.bin")) return {200, firmware};
  if (has("ip-api")) return {200, "{\"status\":\"success\",\"countryCode\":\"UA\",\"city\":\"Poltava\"}"};
  return {};
}
static int asked(const char *part) { int n = 0; for (auto &u : pcAsked) n += u.find(part) != std::string::npos; return n; }
static void shown(const char *name) { canvas.pushSprite(0, 0); dumpCanvas(name); }
static void publish() { home.schedule = schedule; home.scheduleError = scheduleError; }
static String tileText() {
  time_t now = time(nullptr);
  if (!scheduleFresh(home.schedule, true)) return "No data: " + home.scheduleError;
  Outlook o = outlook(home.schedule, now, Grid::On);
  return o.label + " | " + o.value + " | " + o.source;
}
static void later(uint32_t ms) { delay(ms); pcAsked.clear(); }

static void yasnoTest() {
  for (const char *k : {"yasno_region", "yasno_dso", "yasno_city"}) pcMemory[std::string("logins/") + k] = "1";
  pcMemory["logins/yasno_str_name"] = "\xD0\x90 Street";
  pcMemory["logins/yasno_house_nm"] = "12 in 1";
  plannedReply = planned("14.1,15.1,15.2");
  // The server fails at the start: an error, with its number.
  groupStatus = 503;
  check("start, Yasno down", String(updateSchedule()) + " " + scheduleError, "0 Yasno is down, error 503");
  publish();
  check("tile, Yasno down", tileText(), "No data: Yasno is down, error 503");
  renderHome(); shown("yasno_down");
  groupStatus = -1;
  check("start, no answer", String(updateSchedule()) + " " + scheduleError, "0 Yasno unreachable");
  groupStatus = 200;
  check("group found", String(updateSchedule()) + " " + yasnoGroup + " saved " + savedGroup(), "1 15.1 saved 15.1");
  publish();
  check("tile, normal", tileText(), "Power cuts | No more today | Yasno plan");
  check("not by hand", String(groupByHand()), "0");
  // Later failures keep what is known for an hour.
  plannedStatus = 500;
  later(600000);
  check("later, Yasno down", String(updateSchedule()) + " " + scheduleError, "0 Yasno is down, error 500");
  publish();
  check("tile, still the old schedule", tileText(), "Power cuts | No more today | Yasno plan");
  later(3600000);
  check("tile, an hour later", tileText(), "No data: Yasno is down, error 500");
  plannedStatus = 200;
  // No schedule for the group: no information, and not an error.
  plannedReply = planned("14.1");
  check("group without schedule", String(updateSchedule()) + " [" + scheduleError + "]", "1 []");
  publish();
  check("tile, no information", tileText(), "Power cuts | No schedule | Yasno has not published it");
  renderHome(); shown("yasno_no_schedule");
  plannedReply = "{\"15.1\":{\"tod";
  check("reply cut off", String(updateSchedule()) + " " + scheduleError, "0 Yasno's reply was cut off");
  plannedReply = planned("14.1,15.1,15.2");
  // A day later Yasno has given streets and houses new numbers; 8 is now another street.
  streetsReply = "[{\"id\":8,\"value\":\"Long Street\"},{\"id\":9,\"value\":\"\xD0\x90 Street\"}]";
  houseId = "222";
  later(25 * 3600000);
  check("renumbered, found by name", String(updateSchedule()) + " " + yasnoGroup + " " + schedule.byHand, "1 15.1 0");
  check("asked with the new numbers", String(asked("streetId=9&houseId=222")) + asked("query=%D0%90%20Street") + asked("query=12%20in%201"), "111");
  groupReply = "{\"group\":14,\"subgroup\":1}";
  later(25 * 3600000);
  check("moved to another group", String(updateSchedule()) + " " + yasnoGroup + " " + savedGroup(), "1 14.1 14.1");
  groupReply = "{\"group\":15,\"subgroup\":1}";
  streetsReply = "[]";
  later(25 * 3600000);
  check("street renamed, group kept", String(updateSchedule()) + " " + yasnoGroup + " " + schedule.byHand, "1 14.1 1");
  publish();
  drawCuts(); shown("yasno_cuts_by_hand");
  // What the board has now: no names, no saved group, and old numbers that must not be used.
  pcMemory.erase("yasno/group"); pcMemory.erase("logins/yasno_str_name"); pcMemory.erase("logins/yasno_house_nm");
  pcMemory["logins/yasno_street"] = "8"; pcMemory["logins/yasno_house"] = "222";
  pcMemory["logins/yasno_region"] = "3"; pcMemory["logins/yasno_dso"] = "301";
  yasnoGroup = "";
  later(25 * 3600000);
  check("Dnipro without address", String(updateSchedule()) + " " + yasnoGroup + " " + schedule.byHand + " asked " + asked("/addresses/"), "1 15.1 1 asked 0");
  publish();
  check("Dnipro tile", tileText().substring(0, 10), "Power cuts");
  saveGroup("14.1"); yasnoGroup = "";  // chosen on the screen before the update
  later(25 * 3600000);
  check("a chosen group stays", String(updateSchedule()) + " " + yasnoGroup, "1 14.1");
  // Elsewhere, without address and group.
  pcMemory.erase("yasno/group");
  pcMemory["logins/yasno_region"] = pcMemory["logins/yasno_dso"] = "1";
  yasnoGroup = "";
  plannedReply = planned("10.1,10.2,11.1,11.2,12.1,12.2,13.1,13.2,14.1,14.2,15.1,15.2");
  later(25 * 3600000);
  check("group not known", String(updateSchedule()) + " [" + scheduleError + "]", "1 []");
  publish();
  check("tile, choose", tileText(), "Power cuts | Choose group | tap here, needed once");
  openView(View::Home); renderHome(); shown("yasno_choose_tile");
  handleTap(150, 410);
  check("the tile opens the choice", String(view == View::Groups), "1");
  drawGroups(); shown("yasno_choose_page");
  handleTap(16 + 4 * 75 + 30, GROUPS_Y + GROUP_STEP + 20);  // second row, fifth
  check("chosen", savedGroup() + " " + groupChosen + (view == View::Home), "15.1 11");
  if (groupChosen) { groupChosen = false; yasnoGroup = ""; }  // as the network task does
  check("used", String(updateSchedule()) + " " + yasnoGroup + " " + schedule.planned[0].cuts.count, "1 15.1 1");
  publish();
  handleTap(150, 410); bool cuts = view == View::Cuts;
  handleTap(400, 30);
  check("schedule, then change the group", String(cuts) + (view == View::Groups), "11");
  openView(View::Home);
  canvas.loadFont(FONT_TEXT);
  bool fits = true;
  for (const char *t : {"Yasno has not published it", "Yasno is down, error 503", "Yasno refused, error 404", "Yasno's reply was cut off", "tap here, needed once"})
    fits = fits && canvas.textWidth(t) <= CUTS_TILE_W - 2 * PAD;
  check("messages fit", String(fits), "1");
}

static void weatherTest() {
  chosenPlace = placeNamed("Dnipro");
  check("no weather yet", weatherText(home.weather), "--\u00b0");
  check("weather", String(updateWeather()) + " " + weatherText(weather), "1 -4\u00b0");
  check("where", pcAsked.back().substr(pcAsked.back().find("&lat")).c_str(), "&latitude=48.47&longitude=35.04");
  // Eight hours: chance, rain, showers, snow. The first is over.
  auto coming = [](const char *chance, const char *rain, const char *showers, const char *snow) -> String {
    hourly = std::string(",\"hourly\":{\"precipitation_probability\":[") + chance + "],\"rain\":[" + rain + "],\"showers\":[" + showers + "],\"snowfall\":[" + snow + "]}";
    if (!updateWeather()) return String("failed");
    return String(weather.rain ? "rain" : "") + (weather.snow ? "snow" : "");
  };
  const char *none = "0,0,0,0,0,0,0,0", *sure = "90,90,90,90,90,90,90,90", *last = "0,0,0,0,0,0,0,0.1";
  check("dry", coming(none, none, none, none), "");
  check("rain in the last hour", coming(sure, last, none, none), "rain");
  check("showers", coming(sure, none, last, none), "rain");
  check("snow", coming(sure, none, none, last), "snow");
  check("both", coming(sure, last, none, "0,0,0.2,0,0,0,0,0"), "rainsnow");
  check("already over", coming(sure, "2,0,0,0,0,0,0,0", none, none), "");
  check("unlikely", coming("20,20,20,20,20,20,20,29", last, none, last), "");
  check("likely enough", coming("0,0,0,0,0,0,0,30", last, none, none), "rain");
  check("chance not given", coming("null,null,null,null,null,null,null,null", last, none, none), "rain");
  hourly = "";
  check("no forecast, still a temperature", String(updateWeather()) + weather.rain + weather.snow, "100");
  weather.degrees = .4f; check("zero", weatherText(weather), "0\u00b0");
  weather.degrees = -.4f; check("minus zero", weatherText(weather), "0\u00b0");
  weather.degrees = 2.5f; check("plus", weatherText(weather), "+3\u00b0");
  chosenPlace = placeNamed("Lviv");
  check("of another city", weatherText(weather), "--\u00b0");
  chosenPlace = placeNamed("Dnipro");
  later(WEATHER_STALE_MS);
  check("old", weatherText(weather), "--\u00b0");
  weatherStatus = 503;
  check("weather service down", String(updateWeather()), "0");
  weatherStatus = 200;
  updateWeather();
  home.weather = weather;
  home.weather.degrees = -22;
  renderHome(); shown("weather");
  pcClock = clockTime(30, 0, 0) - pcMillis / 1000;  // Wednesday, 00:00: the least room
  home.weather.rain = true; renderHome(); shown("weather_rain");
  home.weather.snow = true; renderHome(); shown("weather_both");
  home.weather.rain = false; renderHome(); shown("weather_snow");
  int clock = 0;
  canvas.loadFont(FONT_CLOCK);
  for (const char *t : {"00:00", "20:44", "08:08", "20:00"}) clock = max(clock, 18 + canvas.textWidth(t));
  canvas.loadFont(FONT_WORD);
  int left = WEATHER_RIGHT - canvas.textWidth("-22\u00b0");
  Serial.printf("clock ends at %d, temperature begins at %d\n", clock, left);
  check("clock and temperature do not touch", clock + 6 <= left ? "yes" : "no", "yes");
  foundPlace = -1;
  canvas.loadFont(FONT_TEXT);
  check("signs beside the clock and the day", clock < 298 - 13 && 323 + 12 < 458 - canvas.textWidth("Wednesday") ? "yes" : "no", "yes");
  check("place found", String(findPlace()) + " " + PLACES[foundPlace].name, "1 Poltava");
}

// What a tap-free update does. "restart" when the new version was started.
static String tryUpdate() {
  try { autoUpdate(); } catch (Restart &) { wifiBusy = false; return "restart"; }
  return "stays";
}
static void offer(const char *version, const char *signature = "good", const char *sum = nullptr) {
  std::string m = std::string("{\\\"product\\\":\\\"") + PRODUCT + "\\\",\\\"version\\\":\\\"" + version + "\\\",\\\"size\\\":5000,\\\"sha256\\\":\\\"" + (sum ? sum : std::string(64, '0')) + "\\\",\\\"notes\\\":\\\"n\\\"}";
  updateReply = "{\"manifest\":\"" + m + "\",\"signature\":\"" + signature + "\"}";
  checkForUpdate();
}
static void updateTest() {
  openView(View::Home);
  later(3600000);
  offer(APP_VERSION);
  check("same version", tryUpdate(), "stays");
  offer("99.0.0", "bad");
  check("not signed", tryUpdate() + " " + updateStatus, "stays Not signed by the owner");
  offer("99.0.0");
  openView(View::Cuts); later(3600000);
  check("page open", tryUpdate(), "stays");
  openView(View::Home); later(5000);
  check("just touched", tryUpdate(), "stays");
  later(UNUSED_MS);
  onTrial = true;
  check("on trial", tryUpdate(), "stays");
  onTrial = false;
  check("installs by itself", tryUpdate() + " " + triesOf("99.0.0"), "restart 1");
  check("not again at once", tryUpdate(), "stays");
  later(INSTALL_AGAIN_MS);
  String more = tryUpdate(); later(INSTALL_AGAIN_MS);
  more += " " + tryUpdate(); later(INSTALL_AGAIN_MS);
  check("a version that keeps failing", more + " " + tryUpdate(), "restart restart stays");
  offer("99.0.1"); later(INSTALL_AGAIN_MS);
  check("the next version", tryUpdate(), "restart");
  offer("99.0.2", "good", std::string(64, '1').c_str()); later(INSTALL_AGAIN_MS);
  check("damaged file", tryUpdate() + " " + updateStatus + " " + (view == View::Home) + wifiBusy + " " + triesOf("99.0.2"), "stays Not installed: File is damaged 10 0");
  offer("99.0.3"); later(INSTALL_AGAIN_MS);
  WiFi.on = false;
  check("no Wi-Fi", tryUpdate(), "stays");
  WiFi.on = true; later(INSTALL_AGAIN_MS);
  check("Wi-Fi is back", tryUpdate(), "restart");
  offer(APP_VERSION);
  openView(View::Software); drawSoftware(); shown("software");
  openView(View::Home);
}

static void lampTest() {
  auto now = [] { return String(lampState.lamp == Lamp::On ? "on" : lampState.lamp == Lamp::Off ? "off" : "?") + " " + lampIs.c_str(); };
  auto press = [&] { handleTap(240, 222); bool asked = lampWanted != Lamp::Unknown; lampRound(); return String(asked) + " " + now(); };
  openView(View::Apps); drawApps(); shown("apps");
  handleTap(16 + APP_STEP + 60, 84 + APP_STEP + 60);
  check("the app opens", String(view == View::Twinkly), "1");
  drawTwinkly(); shown("twinkly_looking");
  handleTap(240, 222);
  check("no switching before the lamp is known", String(lampWanted == Lamp::Unknown), "1");
  lampRound();
  check("no lamp", now() + " " + lampState.error.substring(0, 14), "? off Lamp not found");
  drawTwinkly(); shown("twinkly_none");
  pcLamp = std::string("\x4D\x00\xA8\xC0OKTwinkly_123", 17) + '\0';
  lampRound();
  check("found", now() + " " + lampState.name + " " + lampSetting("address") + lampState.error, "off off Twinkly_123 192.168.0.77");
  drawTwinkly(); shown("twinkly_off");
  handleTap(240, 222); drawTwinkly(); shown("twinkly_turning"); lampRound();
  check("first time on", now(), "on movie");
  drawTwinkly(); shown("twinkly_on");
  check("off", press(), "1 off off");
  lampRunning = true;  // no task here: the rounds are run by hand
  auto lift = [&] { later(200); updateTwinkly(); String asked(brightWanted); lampRound(); return asked + " " + lampState.bright + " " + lampBright; };
  touchDown(BAR_X + 200, BAR_Y); touchMove(BAR_X + 120, BAR_Y + 60); updateTwinkly();
  check("nothing is sent while sliding", String(slideTo) + " " + brightWanted, "30 -1");
  drawTwinkly(); shown("twinkly_slide");
  check("brightness set", lift() + " " + lampDimmed, "30 30 30 1");
  check("and not sent again", lift() + " " + lampDimmed, "-1 30 30 1");
  check("the lamp stays off", now(), "off off");
  touchDown(5, BAR_Y);
  check("left end", lift(), "5 5 5");
  touchDown(475, BAR_Y);
  check("right end", lift(), "100 100 100");
  lampDims = false; touchDown(BAR_X + 200, BAR_Y);
  check("refused", lift() + " " + lampState.error, "50 100 100 Brightness not changed. Try again.");
  drawTwinkly(); shown("twinkly_refused");
  lampDims = true; lampBright = 43; lampRound();
  check("dimmed with the phone", String(lampState.bright), "43");
  touchDown(240, 300); touchMove(100, BAR_Y);
  check("a finger from elsewhere does not slide", String(slideTo), "-1");
  lampIs = "effect"; lampRound();  // switched with the phone
  check("switched elsewhere", now(), "on effect");
  check("off again", press(), "1 off off");
  check("the last show comes back", press(), "1 on effect");
  press();
  lampRefuses = "effect";
  check("a show that is gone", press(), "1 on movie");
  lampRefuses = "";
  lampKey = "k2";  // the phone logged in
  check("login lost", press(), "1 off off");
  lampHears = false;
  check("unplugged", press() + " " + (lampWanted == Lamp::Unknown), "1 ? off 1");
  lampHears = true;
  lampHost = "http://192.168.0.78/"; pcLamp[0] = 0x4E;
  lampRound();
  check("new address", now() + " " + lampSetting("address"), "off off 192.168.0.78");
  WiFi.on = false; lampRound();
  check("no Wi-Fi", now() + " " + lampState.error, "? off Wi-Fi not connected");
  WiFi.on = true; lampRound();
  handleTap(30, 300);
  check("a tap beside the button", String(lampWanted == Lamp::Unknown), "1");
  handleTap(34, 36);
  check("back", String(view == View::Apps), "1");
  openView(View::Home);
}

static void batteryTest() {
  const time_t now = clockTime(22, 15, 2);
  auto reading = [&](time_t from, time_t to, std::function<int(float)> soc, std::function<bool(float)> off) {
    std::string s;
    for (time_t t = from; t < to; t += 300) {
      float h = (t - localTime(t, 0)) / 3600.0f;
      s += std::string(s.empty() ? "" : ",") + "{\"time\":\"" + std::to_string((long)t) + "\",\"itemList\":[{\"key\":\"soc\",\"value\":\"" + std::to_string(soc(h)) +
           "\"},{\"key\":\"gridVoltageL1l2\",\"value\":\"" + (off(h) ? "20.00" : "236.50") + "\"}]}";
    }
    historyReply = {200, "{\"success\":true,\"dataList\":[" + s + "]}"};
  };
  auto soc = [](float h) { return (int)(h < 4 ? 100 - h * 11 : h < 7 ? 56 + (h - 4) * 14.6 : h < 13 ? 100 : 100 - (h - 13) * 12); };
  auto off = [](float h) { return h < 4 || h >= 13; };
  openView(View::Home);
  handleTap(120, 230);
  check("the Deye tile opens the chart", String(view == View::Battery) + batteryAsked, "11");
  drawBatteryPage(now); shown("battery_asking");
  accessToken = inverterSn = ""; lastError = "";
  check("before the login", String(readBatteryDay(now)) + " " + batteryDay.error, "0 Connecting to Deye...");
  accessToken = "t"; inverterSn = "1";
  reading(localTime(now, 0) - 1800, now, soc, off);  // the last half hour of yesterday must not count
  check("read", String(readBatteryDay(now)) + batteryDay.valid + " " + batteryDay.soc[0] + " " + batteryDay.soc[12 * 14] + " " + batteryDay.soc[12 * 16] + " " + batteryDay.off[0] + batteryDay.off[12 * 8], "11 100 88 -1 10");
  check("the day asked for", historyBody.substr(historyBody.find("startAt")).substr(0, 42).c_str(), "startAt\":\"2026-12-22\",\"endAt\":\"2026-12-23\"");
  check("in short", batteryText(batteryDay), "Lowest 56%, highest 100%");
  drawBatteryPage(now); shown("battery_today");
  touchDown(PLOT_X + 2 * 16, 200);
  check("touch reads the value", batteryText(batteryDay), "02:00  78%  -11% per hour");
  touchMove(PLOT_X + 14 * 16 + 1, 300);
  check("and follows the finger", batteryText(batteryDay), "14:00  88%  -12% per hour");
  drawBatteryPage(now); shown("battery_touch");
  touchMove(PLOT_X + 5 * 16 + 8, 300);
  check("charging", batteryText(batteryDay), "05:30  77%  +15% per hour");
  touchMove(PLOT_X + 10 * 16, 300);
  check("resting", batteryText(batteryDay), "10:00  100%");
  touchMove(PLOT_X + 13 * 16, 300);
  check("the grid just went", batteryText(batteryDay), "13:00  100%  -12% per hour");
  touchMove(PLOT_X + 20 * 16, 300);
  check("later than now", batteryText(batteryDay), "20:00  no data");
  historyReply = {500, "{\"success\":false,\"msg\":\"busy\"}"};
  check("a failed refresh keeps the chart", String(readBatteryDay(now)) + batteryDay.valid, "01");
  handleTap(50, 436);
  check("day before", String(batteryBack) + " " + batteryAt + " " + readBatteryDay(now) + batteryDay.valid + " " + batteryDay.error, "1 -1 00 Cloud: busy");
  drawBatteryPage(now); shown("battery_failed");
  reading(localTime(now, -1), localTime(now, 0), [](float h) { return h >= 9 && h < 11 ? 100 - (int)((h - 9) * 9) : h >= 11 && h < 12 ? 82 + (int)((h - 11) * 18) : 100; }, [](float h) { return h >= 9 && h < 11; });
  readBatteryDay(now); drawBatteryPage(now); shown("battery_yesterday");
  historyReply = {200, "{\"success\":true,\"dataList\":[]}"};
  for (int i = 0; i < 9; i++) handleTap(50, 436);
  check("a week back at most", String(batteryBack), "6");
  readBatteryDay(now);
  check("empty day", batteryDay.error, "Deye has no battery data for this day.");
  drawBatteryPage(now); shown("battery_empty");
  for (int i = 0; i < 9; i++) handleTap(430, 436);
  check("and today again", String(batteryBack), "0");
  handleTap(34, 36);
  check("back to the main page", String(view == View::Home), "1");
}

static void climateTest() {
  const time_t now = clockTime(22, 15);
  pcMemory["logins/salus_email"] = "a"; pcMemory["logins/salus_md5"] = "b";
  // 05:30 24.5, 09:00 23, 12:30 23, 18:00 23, 20:00 24, 23:00 21.5; Wednesday has two steps.
  for (char d : std::string("0123456")) salusHas[std::string("A0") + d] = "5NH590G0&lt;NG0B0G0D0H0G0E5";
  salusHas["A02"] = "000000000000000060F0F0E5";
  for (auto &a : std::map<std::string, std::string>{{"A84", "2230"}, {"A85", "2300"}, {"A87", "0"}, {"A88", "0"}, {"A89", "0"}, {"A92", "0"}, {"S10", "0"}, {"online", "1"}}) salusHas[a.first] = a.second;
  const auto weekBefore = salusHas;
  auto read = [&](time_t at) { bool ok = updateClimate(); endHold(at); home.climate = climate; return ok; };
  auto line = [&](time_t at) { return climateLine(home.climate, at, tempNote); };
  auto send = [&](time_t at) { later(2100); updateClimatePage(); int w = tempWanted; if (w) { tempNote = setClimate(w, at); tempWanted = 0; home.climate = climate; } return String(w); };
  auto state = [&] { return String(salusHas["A85"].c_str()) + " " + salusHas["A88"].c_str(); };
  openView(View::Home);
  home.climate = Climate(); home.climateError = "";
  handleTap(360, 230);
  check("the temperature tile opens its page", String(view == View::Climate), "1");
  drawClimatePage(now); shown("climate_asking");
  check("read", String(read(now)) + " " + climate.week[1].count + " " + climate.week[2].count, "1 6 2");
  check("first step", cutTime(climate.week[0].step[0].at, true) + " " + degreesText(climate.week[0].step[0].temp), "05:30 24.5\u00b0");
  check("Wednesday", cutTime(climate.week[2].step[1].at, true) + " " + degreesText(climate.week[2].step[1].temp), "22:00 21.5\u00b0");
  check("damaged schedule", String(parseClimateDay("5NH590G0").count) + parseClimateDay("90G05NH5000000000000000").count + parseClimateDay("zzzzzzzzzzzzzzzzzzzzzzzz").count, "000");
  check("on schedule", line(now), "Schedule: 23.0\u00b0 from 18:00");
  check("the next step is tomorrow", line(clockTime(22, 23, 30)), "Schedule: 22.0\u00b0 from tomorrow 06:00");
  drawClimatePage(now); shown("climate_schedule");
  tapClimatePage(410, 150, now); tapClimatePage(410, 150, now); tapClimatePage(410, 150, now); tapClimatePage(60, 150, now);
  updateClimatePage();
  check("nothing is sent while choosing", String(tempDraft) + " " + tempWanted + " " + salusSets, "2400 0 0");
  drawClimatePage(now); shown("climate_choosing");
  check("sent", send(now) + " " + tempNote + state() + " " + salusSets, "2400 2400 1 1");
  check("only the temperature and the hold", salusSent.c_str(), "devId=7&name1=A85&value1=2400&name2=A88&value2=1");
  check("until the next step", line(now), "Only until 18:00, then the schedule");
  drawClimatePage(now); shown("climate_hold");
  read(clockTime(22, 17, 59));
  check("it stays until then", state() + " " + salusSets, "2400 1 1");
  salusTakes = false; read(clockTime(22, 18, 0));
  check("the cloud did not end it", state() + " " + (holdUntil() == clockTime(22, 18)), "2400 1 1");
  check("and the page says so", line(clockTime(22, 18, 0)), "Going back to the schedule...");
  salusTakes = true; read(clockTime(22, 18, 1));
  check("so it is asked again", state() + " " + (long)holdUntil() + " " + salusSent.c_str(), "2400 0 0 devId=7&name1=A88&value1=0");
  int sets = salusSets; read(clockTime(22, 18, 2));
  check("and then left alone", String(salusSets - sets), "0");
  salusHas["A88"] = "1"; read(clockTime(22, 20, 5));
  check("a hold set with the phone is left alone", state() + " " + line(now), "2400 1 Set with the phone, not by the schedule");
  tapClimatePage(240, 255, now);
  check("back to schedule", send(now) + " " + tempNote + state(), "-1 2400 0");
  salusHas["A85"] = "2300"; read(now);
  salusTakes = false; tapClimatePage(410, 150, now); send(now);
  check("not taken", tempNote + " " + state(), "The thermostat did not take it. Try again. 2300 0");
  drawClimatePage(now); shown("climate_refused");
  salusTakes = true; salusComplains = true; tapClimatePage(410, 150, now); send(now);
  check("taken in spite of an error", tempNote + state(), "2350 1");
  salusComplains = false;
  salusHas["A92"] = "1"; salusHas["A88"] = "0"; read(now); tapClimatePage(60, 150, now); send(now);
  check("manual mode", tempNote + state() + " " + salusSent.c_str(), "2300 0 devId=7&name1=A85&value1=2300");
  check("manual line", line(now), "Manual mode: stays until you change it");
  salusHas["A92"] = "0";
  sets = salusSets;
  for (const char *k : {"A89", "S10"}) {
    salusHas[k] = "1"; read(now);
    tapClimatePage(410, 150, now);
    check(k, line(now) + " " + send(now), k[0] == 'A' ? "The thermostat is switched off 0" : "Holiday mode is on 0");
    salusHas[k] = "0";
  }
  salusHas["online"] = "0"; read(now); tapClimatePage(410, 150, now);
  check("offline", line(now) + " " + send(now) + " " + (salusSets - sets), "No fresh data 0 0");
  salusHas["online"] = "1"; read(now);
  salusHas["A85"] = "3500"; read(now); tapClimatePage(410, 150, now);
  check("no more than the thermostat allows", String(tempDraft), "3500");
  tempDraft = 0;
  bool same = true;
  for (auto &a : weekBefore) if (a.first < "A07") same = same && salusHas[a.first] == a.second;
  check("the schedule was never written", String(same), "1");
  salusHas["A85"] = "2300"; read(now);
  tapClimatePage(430, 436, now); drawClimatePage(now); shown("climate_wednesday");
  for (int i = 0; i < 9; i++) tapClimatePage(430, 436, now);
  check("a week at most", String(climateDay), "6");
  handleTap(34, 36);
  check("back from the thermostat", String(view == View::Home), "1");
}

int main(int argc, char **argv) {
  setvbuf(stdout, nullptr, _IOFBF, 1 << 20);
  pcWeb = answer;
  const std::string part = argc > 1 ? argv[1] : "";
  if (part == "services") { yasnoTest(); weatherTest(); updateTest(); lampTest(); batteryTest(); climateTest(); }
  if (part == "screens") { sampleScreens(); alertsTest(); }
  if (part == "games") { gameTest(); animalsTest(); brownCardTest(); }
  if (pcLocks) puts("CHECK FAILED a lock was not given back");
  puts("FINISHED");
}
