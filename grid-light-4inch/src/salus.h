// Salus RT310i thermostat, read through the Salus cloud (Arrayent), the same
// way as salus.py does it.
#pragma once

// DigiCert Global Root G2: the root of the Salus cloud's HTTPS certificate (valid until 2038).
static const char SALUS_ROOT_CA[] =
    "-----BEGIN CERTIFICATE-----\n"
    "MIIDjjCCAnagAwIBAgIQAzrx5qcRqaC7KGSxHQn65TANBgkqhkiG9w0BAQsFADBh\n"
    "MQswCQYDVQQGEwJVUzEVMBMGA1UEChMMRGlnaUNlcnQgSW5jMRkwFwYDVQQLExB3\n"
    "d3cuZGlnaWNlcnQuY29tMSAwHgYDVQQDExdEaWdpQ2VydCBHbG9iYWwgUm9vdCBH\n"
    "MjAeFw0xMzA4MDExMjAwMDBaFw0zODAxMTUxMjAwMDBaMGExCzAJBgNVBAYTAlVT\n"
    "MRUwEwYDVQQKEwxEaWdpQ2VydCBJbmMxGTAXBgNVBAsTEHd3dy5kaWdpY2VydC5j\n"
    "b20xIDAeBgNVBAMTF0RpZ2lDZXJ0IEdsb2JhbCBSb290IEcyMIIBIjANBgkqhkiG\n"
    "9w0BAQEFAAOCAQ8AMIIBCgKCAQEAuzfNNNx7a8myaJCtSnX/RrohCgiN9RlUyfuI\n"
    "2/Ou8jqJkTx65qsGGmvPrC3oXgkkRLpimn7Wo6h+4FR1IAWsULecYxpsMNzaHxmx\n"
    "1x7e/dfgy5SDN67sH0NO3Xss0r0upS/kqbitOtSZpLYl6ZtrAGCSYP9PIUkY92eQ\n"
    "q2EGnI/yuum06ZIya7XzV+hdG82MHauVBJVJ8zUtluNJbd134/tJS7SsVQepj5Wz\n"
    "tCO7TG1F8PapspUwtP1MVYwnSlcUfIKdzXOS0xZKBgyMUNGPHgm+F6HmIcr9g+UQ\n"
    "vIOlCsRnKPZzFBQ9RnbDhxSJITRNrw9FDKZJobq7nMWxM4MphQIDAQABo0IwQDAP\n"
    "BgNVHRMBAf8EBTADAQH/MA4GA1UdDwEB/wQEAwIBhjAdBgNVHQ4EFgQUTiJUIBiV\n"
    "5uNu5g/6+rkS7QYXjzkwDQYJKoZIhvcNAQELBQADggEBAGBnKJRvDkhj6zHd6mcY\n"
    "1Yl9PMWLSn/pvtsrF9+wX3N3KjITOYFnQoQj8kVnNeyIv/iPsGEMNKSuIEyExtv4\n"
    "NeF22d+mQrvHRAiGfzZ0JFrabA0UWTW98kndth/Jsw1HKj2ZL7tcu7XUIOGZX1NG\n"
    "Fdtom/DzMNU+MeKNhJ7jitralj41E6Vf8PlwUHBHQRFXGU7Aj64GxJUTFy8bJZ91\n"
    "8rGOmaFvE7FBcf6IKshPECBV1/MUReXgRPTqh5Uykw7+U0b6LJ3/iyK5S9kJRaTe\n"
    "pLiaWN0bfVKfjllDiIGknibVb63dDcY3fe0Dkhvld1927jyNxF1WW6LZZm6zNTfl\n"
    "MrY=\n"
    "-----END CERTIFICATE-----\n";

#define SALUS_HOST "https://sal-emea-p01-api.arrayent.com"

// One day of the thermostat's schedule: up to 6 steps, in order.
struct ClimateDay {
  struct { int16_t at, temp; } step[6];  // minutes after midnight, 0.01 deg C
  int count = 0;
};
struct Climate {
  bool     valid = false;
  bool     online = false;
  bool     off = false;       // thermostat switched off
  bool     heating = false;   // boiler is being asked for heat right now
  bool     hold = false;      // a temperature set by hand, for a while
  bool     manual = false;    // the schedule is not used
  bool     holiday = false;
  float    room = NAN;        // deg C
  float    target = NAN;      // deg C
  ClimateDay week[7];         // from Monday
  uint32_t fetchedAt = 0;     // millis()
};
static Climate climate;
static String climateError;
static bool climateLoginRejected = false;
static String salusToken, salusUser, salusDevice;  // the last as "devId=..."

// ---------- Small XML reader ----------
// Finds the next <name> element at or after `from`, whatever its namespace
// prefix. Returns false when there is none; otherwise fills in its content and
// moves `from` behind it.
static bool nextElement(const String &xml, const char *name, int &from, String &content) {
  const int len = strlen(name);
  for (int i = xml.indexOf(name, from); i >= 0; i = xml.indexOf(name, i + 1)) {
    int lt = xml.lastIndexOf('<', i);
    if (lt < 0 || xml[lt + 1] == '/') continue;
    // Either <name or <prefix:name
    if (i != lt + 1 && (xml[i - 1] != ':' || xml.substring(lt, i).indexOf(' ') >= 0)) continue;
    char after = xml[i + len];
    if (after != '>' && after != ' ' && after != '/') continue;
    int gt = xml.indexOf('>', i);
    if (gt < 0) return false;
    if (xml[gt - 1] == '/') { content = ""; from = gt + 1; return true; }
    String closing = "</" + xml.substring(lt + 1, i + len) + ">";
    int end = xml.indexOf(closing, gt);
    if (end < 0) return false;
    content = xml.substring(gt + 1, end);
    from = end + closing.length();
    return true;
  }
  return false;
}

static String elementText(const String &xml, const char *name) {
  int from = 0;
  String s;
  return nextElement(xml, name, from, s) ? s : String();
}

static float salusTemp(const String &v) {
  int t = v.toInt();
  // 5000, 7000 and 8000 are the thermostat's sensor error codes.
  if (v.isEmpty() || t == 5000 || t == 7000 || t == 8000) return NAN;
  return t / 100.0f;
}

// Six steps of four letters: hour, minute, degrees, tenths, each counted from '0',
// but 47 is '-' and 48 is an apostrophe. Unused steps are "0000".
static ClimateDay parseClimateDay(String s) {
  s.replace("&lt;", "<"); s.replace("&gt;", ">"); s.replace("&apos;", "'"); s.replace("&#39;", "'");
  ClimateDay d;
  if (s.length() != 24) return d;
  for (int i = 0; i < 24; i += 4) {
    int v[4];
    for (int k = 0; k < 4; k++) v[k] = s[i + k] == '-' ? 47 : s[i + k] == '\'' ? 48 : s[i + k] - '0';
    if (!v[0] && !v[1] && !v[2] && !v[3]) continue;
    const int at = v[0] * 60 + v[1], temp = v[2] * 100 + v[3] * 10;
    if (v[0] < 0 || v[0] > 23 || v[1] < 0 || v[1] > 59 || v[3] < 0 || v[3] > 9 || temp < 500 || temp > 3500 ||
        (d.count && at <= d.step[d.count - 1].at)) return ClimateDay();  // not understood: show none rather than a wrong one
    d.step[d.count].at = at;
    d.step[d.count++].temp = temp;
  }
  return d;
}

// Reads the attribute list of one device. False if it is not a thermostat.
static bool parseClimate(const String &xml, Climate &c) {
  int from = 0;
  bool found = false;
  String attr;
  while (nextElement(xml, "attrList", from, attr)) {
    String name = elementText(attr, "name"), value = elementText(attr, "value");
    if (name == "A84") { c.room = salusTemp(value); found = true; }
    else if (name == "A85") c.target = salusTemp(value);
    else if (name == "A87") c.heating = value == "1";
    else if (name == "A88") c.hold = value == "1";
    else if (name == "A92") c.manual = value == "1";
    else if (name == "S10") c.holiday = value == "1";
    else if (name.length() == 3 && name >= "A00" && name <= "A06") c.week[name[2] - '0'] = parseClimateDay(value);
    else if (name == "A89") c.off = value == "1";
    else if (name == "online") c.online = value == "1";
  }
  c.valid = found;
  return found;
}

// ---------- Requests ----------
static String urlEncode(const String &s) {
  String out;
  char hex[4];
  for (char ch : s) {
    if (isalnum((unsigned char)ch) || strchr("-_.~", ch)) out += ch;
    else { snprintf(hex, sizeof hex, "%%%02X", (uint8_t)ch); out += hex; }
  }
  return out;
}

static int salusPost(const String &path, const char *type, const String &body, String &reply) {
  WiFiClientSecure client;
  client.setCACert(SALUS_ROOT_CA);
  HTTPClient http;
  http.setTimeout(20000);
  if (!http.begin(client, String(SALUS_HOST) + path)) return -1;
  http.addHeader("Content-Type", type);
  int status = http.POST(body);
  reply = http.getString();
  http.end();
  return status;
}

static bool salusLogin() {
  const String hashes[] = {login("salus_md5"), login("salus_md5_old")};
  for (const String &hash : hashes) {
    if (hash.isEmpty()) continue;
    JsonDocument req, doc;
    req["username"] = login("salus_email");
    req["password"] = hash;
    String body, reply;
    serializeJson(req, body);
    int status = salusPost("/acc/applications/SalusService/sessions", "application/json", body, reply);
    if (status <= 0) { climateError = "Salus unreachable"; return false; }
    if (!deserializeJson(doc, reply) && !doc["securityToken"].isNull()) {
      salusToken = doc["securityToken"].as<String>();
      salusUser = doc["userId"].as<String>();
      Serial.println("Logged in to Salus.");
      return true;
    }
    Serial.printf("Salus login -> HTTP %d\n", status);
    climateLoginRejected = status == 401 || status == 403;
  }
  climateError = "Salus login failed";
  return false;
}

// True when the XML ends with the closing tag of its outermost element. A
// reply can arrive cut off, and must not be mistaken for "no thermostat".
static bool isComplete(const String &xml) {
  int start = xml.indexOf('<');
  while (start >= 0 && (xml[start + 1] == '?' || xml[start + 1] == '!')) start = xml.indexOf('<', start + 1);
  if (start < 0) return false;
  int end = start + 1;
  while (end < (int)xml.length() && !strchr(" >/\r\n\t", xml[end])) end++;
  return xml.lastIndexOf("</" + xml.substring(start + 1, end) + ">") > start;
}

static bool salusCall(const char *method, const String &params, String &reply) {
  int status = 0;
  for (int attempt = 1; attempt <= 3; attempt++) {
    status = salusPost(String("/zdk/services/zamapi/") + method,
                       "application/x-www-form-urlencoded",
                       params + "&secToken=" + urlEncode(salusToken), reply);
    if (status > 0 && isComplete(reply)) break;
    Serial.printf("Salus %s: attempt %d incomplete (HTTP %d, %u bytes)\n", method, attempt, status, reply.length());
    if (attempt == 3) { climateError = "Salus unreachable"; return false; }
    delay(500);
  }
  if (status != 200 || elementText(reply, "errorCode").length()) {
    Serial.printf("Salus %s -> HTTP %d: %s\n", method, status, elementText(reply, "errorMsg").c_str());
    climateError = "Salus error";
    salusToken = "";  // most likely expired: log in again next time
    return false;
  }
  return true;
}

static bool updateClimate() {
  climateLoginRejected = false;
  if (login("salus_email").isEmpty() || login("salus_md5").isEmpty()) { climateError = "Not set up"; climateLoginRejected = true; return false; }
  if (WiFi.status() != WL_CONNECTED) { climateError = "Wi-Fi not connected"; return false; }
  if (salusToken.isEmpty() && !salusLogin()) return false;
  String list, dev;
  if (!salusCall("getDeviceList", "userId=" + urlEncode(salusUser), list)) return false;
  int from = 0;
  while (nextElement(list, "devList", from, dev)) {
    String params = "devId=" + urlEncode(elementText(dev, "devId")), type = elementText(dev, "typeId"), attrs;
    if (type.length()) params += "&deviceTypeId=" + urlEncode(type);
    if (!salusCall("getDeviceAttributesWithValues", params, attrs)) return false;
    Climate c;
    if (!parseClimate(attrs, c)) continue;
    salusDevice = "devId=" + urlEncode(elementText(dev, "devId"));
    c.fetchedAt = millis();
    climate = c;
    climateError = "";
    Serial.printf("Room %.1f C, target %.1f C, heating %d, off %d, online %d\n", c.room, c.target, c.heating, c.off, c.online);
    return true;
  }
  climateError = "No thermostat found";
  return false;
}
