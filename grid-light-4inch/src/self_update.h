// Updates over Wi-Fi. A release on GitHub has two files: update.json (version,
// size, checksum and notes, signed) and firmware.bin. The board accepts only
// what is signed with the key on the owner's computer. It writes the new version
// beside the old one, and keeps it only once it has got online and checked for
// updates by itself; otherwise the old version starts again.
// New versions install by themselves, without a tap, when nobody uses the screen.
#pragma once
#include <Update.h>
#include <esp_ota_ops.h>
#include <mbedtls/base64.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
#include "version.h"

static const char *PRODUCT = "smart-home-4848s040";  // other devices' files are refused
static String updateSite = "https://github.com/yuriygavriluk/smart-home-screen/releases";
static const char UPDATE_KEY[] = R"(
-----BEGIN PUBLIC KEY-----
MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAE6NeOgl33LQzP9+1aWr268dpzCHc4
0eN/1PYnD91Oksd5va1lVx42yEV39M/Kt4z/vcGRizVCJco4EhJyrIStCw==
-----END PUBLIC KEY-----
)";
static const uint32_t UPDATE_CHECK_MS = 10 * 60000UL, UPDATE_RETRY_MS = 10 * 60000UL;
static const uint32_t UNUSED_MS = 30000, INSTALL_AGAIN_MS = 30 * 60000UL;
static const int MAX_TRIES = 3;  // starts of one version: a power cut can spoil one too
#ifdef SCREEN_TEST
static const uint32_t TRIAL_MS = 60000;
#else
static const uint32_t TRIAL_MS = 600000;  // how long a new version has to prove itself
#endif

struct Release { String version, notes, sha256; uint32_t size = 0; };
static Release offered;            // guarded by homeLock
static String updateStatus;        // guarded by homeLock
static volatile bool checkNow = false, checking = false;
static volatile bool onTrial = false;
static uint32_t checkedAt = 0;

// Tells the framework that this program itself decides whether to keep an update.
// Without extern "C" the framework does not see it, and keeps even a crashing version.
extern "C" bool verifyRollbackLater() { return true; }

static void startTrial() {
  esp_ota_img_states_t state;
  onTrial = esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
            state == ESP_OTA_IMG_PENDING_VERIFY;
  Serial.printf("Version %s in %s%s\n", APP_VERSION, esp_ota_get_running_partition()->label, onTrial ? ", on trial" : "");
#ifdef SCREEN_TEST
  if (strstr(APP_VERSION, ".99")) abort();  // stands for a version that cannot start
#endif
}

static void endTrial() {
  if (!onTrial) return;
  onTrial = false;
  esp_ota_mark_app_valid_cancel_rollback();
  Serial.println("Update kept.");
}

// Called from loop().
static void watchTrial() {
  if (!onTrial || millis() < TRIAL_MS) return;
  Serial.println("Update undone: it did not get online.");
  showMessage("Going back", "The new version did not work.");
  delay(1500);
  esp_ota_mark_app_invalid_rollback_and_reboot();
}

// ---------- How often a version was tried ----------
static int triesOf(const String &version) {
  Preferences p;
  int n = 0;
  if (p.begin("update", true) && p.isKey("version") && p.getString("version") == version) n = p.getInt("tries", 0);
  p.end();
  return n;
}
static void countTry(const String &version) {
  int n = triesOf(version) + 1;
  Preferences p;
  if (!p.begin("update", false)) return;
  p.putString("version", version);
  p.putInt("tries", n);
  p.end();
}

// ---------- Checks ----------
static String hexText(const uint8_t *bytes, int n) {
  String s;
  char h[3];
  for (int i = 0; i < n; i++) { snprintf(h, sizeof h, "%02x", bytes[i]); s += h; }
  return s;
}

static bool isSigned(const String &message, const String &signature) {
  uint8_t hash[32], sig[128];
  size_t n = 0;
  if (mbedtls_base64_decode(sig, sizeof sig, &n, (const uint8_t *)signature.c_str(), signature.length())) return false;
  mbedtls_sha256((const uint8_t *)message.c_str(), message.length(), hash, 0);
  mbedtls_pk_context key;
  mbedtls_pk_init(&key);
  bool ok = !mbedtls_pk_parse_public_key(&key, (const uint8_t *)UPDATE_KEY, sizeof UPDATE_KEY) &&
            !mbedtls_pk_verify(&key, MBEDTLS_MD_SHA256, hash, sizeof hash, sig, n);
  mbedtls_pk_free(&key);
  return ok;
}

// Compares versions such as 1.10.0 and 1.9.2 by their numbers.
static bool isNewer(const String &a, const String &b) {
  int x[3] = {}, y[3] = {};
  if (sscanf(a.c_str(), "%d.%d.%d", x, x + 1, x + 2) != 3 || sscanf(b.c_str(), "%d.%d.%d", y, y + 1, y + 2) != 3) return false;
  for (int i = 0; i < 3; i++) if (x[i] != y[i]) return x[i] > y[i];
  return false;
}

// Reads update.json. Returns what is wrong with it, or nothing.
static String parseRelease(const String &reply, Release &r) {
  JsonDocument outer, m;
  if (deserializeJson(outer, reply)) return "Bad reply";
  String manifest = outer["manifest"] | "";
  if (!isSigned(manifest, outer["signature"] | "")) return "Not signed by the owner";
  if (deserializeJson(m, manifest) || strcmp(m["product"] | "", PRODUCT)) return "Not for this device";
  r.version = m["version"] | "";
  r.notes = m["notes"] | "";
  r.sha256 = m["sha256"] | "";
  r.size = m["size"] | 0;
  return r.version.length() && r.sha256.length() == 64 && r.size ? "" : "Bad reply";
}

// ---------- Download ----------
// Opens a file of the release and follows GitHub's redirect to its file store.
struct Download {
  WiFiClientSecure secure;
#ifdef SCREEN_TEST
  WiFiClient plain;  // tests use a server on the PC
#endif
  HTTPClient http;
  int open(const String &path) {
    secure.useBuiltinCACertBundle();
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.setTimeout(15000);
    String url = updateSite + path;
#ifdef SCREEN_TEST
    if (url.startsWith("http://")) return http.begin(plain, url) ? http.GET() : -1;
#endif
    return http.begin(secure, url) ? http.GET() : -1;
  }
  ~Download() { http.end(); }
};

// Runs in the network task.
static bool checkForUpdate() {
  checking = true;
  Release r;
  String problem;
  {
    Download d;
    int status = d.open("/latest/download/update.json");
    if (status == 200) problem = parseRelease(d.http.getString(), r);
    else problem = status == 404 ? "No release found" : "GitHub unreachable";
    if (problem.length()) Serial.printf("Update check: %s (HTTP %d)\n", problem.c_str(), status);
  }
  bool ok = problem.isEmpty(), newer = ok && isNewer(r.version, APP_VERSION);
  if (ok) {
    Serial.printf("Update check: newest is %s, installed %s\n", r.version.c_str(), APP_VERSION);
    endTrial();  // online, and able to receive the next update
  }
  xSemaphoreTake(homeLock, portMAX_DELAY);
  if (ok) offered = newer ? r : Release();
  updateStatus = ok ? "" : problem;
  xSemaphoreGive(homeLock);
  if (ok) updateReady = newer;
  checkedAt = millis();
  checking = false;
  homeChanged = uiDirty = true;
  return ok;
}

static void drawProgress(int percent) {
  canvas.fillScreen(C_BG);
  text(FONT_TITLE, C_TEXT, middle_center, "Updating", 240, 180);
  text(FONT_TEXT, C_MUTED, middle_center, "The old version stays until this is done.", 240, 232);
  canvas.fillSmoothRoundRect(60, 270, 360, 18, 9, C_TILE);
  if (percent > 0) canvas.fillSmoothRoundRect(60, 270, max(18, 360 * percent / 100), 18, 9, C_GREEN);
  text(FONT_TEXT, C_MUTED, middle_center, String(percent) + "%", 240, 318);
  canvas.pushSprite(0, 0);
}

// Writes the new version to the free half of the memory. Returns the problem.
static String downloadUpdate(const Release &r) {
  Download d;
  int status = d.open("/download/v" + r.version + "/firmware.bin");
  if (status != 200) return status == 404 ? "File not found" : "GitHub unreachable";
  if (d.http.getSize() != (int)r.size) return "Wrong file size";
  if (!Update.begin(r.size)) return String("Cannot start: ") + Update.errorString();
  static uint8_t part[4096];
  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);
  auto *stream = d.http.getStreamPtr();
  uint32_t done = 0, lastData = millis();
  int shown = -1;
  String problem;
  while (done < r.size && problem.isEmpty()) {
    int n = stream->available();
    if (n > 0) n = stream->read(part, min<uint32_t>(min<int>(n, sizeof part), r.size - done));
    if (n > 0) {
      lastData = millis();
      mbedtls_sha256_update(&sha, part, n);
      if (Update.write(part, n) != (size_t)n) problem = "Cannot write";
      done += n;
      int percent = (uint64_t)done * 100 / r.size;
      if (percent / 4 != shown) { shown = percent / 4; drawProgress(percent); }
    } else if (millis() - lastData > 15000 || !stream->connected()) {
      problem = "Download was cut off";
    } else {
      delay(5);
    }
  }
  uint8_t hash[32];
  mbedtls_sha256_finish(&sha, hash);
  mbedtls_sha256_free(&sha);
  if (problem.isEmpty() && hexText(hash, 32) != r.sha256) problem = "File is damaged";
  if (problem.isEmpty() && !Update.end()) problem = String("Cannot finish: ") + Update.errorString();
  if (problem.length()) Update.abort();
  return problem;
}

static bool installUpdate() {
  xSemaphoreTake(homeLock, portMAX_DELAY);
  Release r = offered;
  xSemaphoreGive(homeLock);
  if (r.version.isEmpty()) return false;
  Serial.printf("Installing %s\n", r.version.c_str());
  wifiBusy = true;  // the clouds can wait
  drawProgress(0);
  String problem = WiFi.status() == WL_CONNECTED ? downloadUpdate(r) : "Wi-Fi not connected";
  if (problem.isEmpty()) {
    countTry(r.version);
    Serial.printf("Installed %s, restarting\n", r.version.c_str());
    showMessage("Restarting", "with version " + r.version);
    delay(1200);
    ESP.restart();
  }
  Serial.printf("Update failed: %s\n", problem.c_str());
  xSemaphoreTake(homeLock, portMAX_DELAY);
  updateStatus = "Not installed: " + problem;
  xSemaphoreGive(homeLock);
  wifiBusy = false;
  return false;
}

// Called from loop(): installs a new version once nobody uses the screen. One that
// was undone MAX_TRIES times waits for a tap, or for the next version.
static void autoUpdate() {
  static uint32_t notBefore = 0;
  if (!updateReady || onTrial || wifiBusy || checking || view != View::Home) return;
  if (millis() - lastTouchAt < UNUSED_MS || (int32_t)(millis() - notBefore) < 0) return;
  notBefore = millis() + INSTALL_AGAIN_MS;
  xSemaphoreTake(homeLock, portMAX_DELAY);
  String version = offered.version;
  xSemaphoreGive(homeLock);
  if (triesOf(version) >= MAX_TRIES) return;
  installUpdate();
  uiDirty = true;
}

// ---------- Page in the settings ----------
static void drawSoftware() {
  xSemaphoreTake(homeLock, portMAX_DELAY);
  Release r = offered;
  String status = updateStatus;
  xSemaphoreGive(homeLock);
  titleBar("Software");
  text(FONT_TEXT, C_MUTED, middle_left, "Installed version", 36, 100);
  text(FONT_TEXT, C_TEXT, middle_right, APP_VERSION, 444, 100);
  bool ready = r.version.length();
  if (checking || checkNow) status = "Checking...";
  else if (status.isEmpty()) status = checkedAt ? ready ? "" : "This is the newest version. New ones install by themselves." : "Not checked yet";
  if (status.isEmpty() && esp_ota_get_last_invalid_partition()) status = "The last update did not work and was undone.";
  if (ready) {
    canvas.fillSmoothRoundRect(16, 128, 448, 188, 18, C_TILE);
    text(FONT_TITLE, C_TEXT, middle_left, "Version " + r.version, 36, 162);
    wrappedText(C_MUTED, r.notes.length() > 140 ? r.notes.substring(0, 140) + "..." : r.notes, 36, 202, 408);
  }
  wrappedText(C_MUTED, status, 36, ready ? 340 : 150, 408);
  if (ready) button(16, 396, 218, 60, "Install", C_GREEN, C_WHITE);
  button(246, 396, 218, 60, "Check now");
}

static void tapSoftware(int x, int y) {
  if (backTapped(x, y)) openView(View::Settings);
  else if (in(x, y, 240, 386, 240, 94)) checkNow = true;
  else if (in(x, y, 0, 386, 240, 94)) { installUpdate(); openView(View::Software); }
}
