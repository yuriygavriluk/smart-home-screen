// Logins and the address live in the board's own memory, never in the program:
// the program file is published. tools/device_logins.py sends them over USB.
#pragma once
#include <Preferences.h>

// A key has at most 15 letters.
static const char *LOGIN_KEYS[] = {
    "deye_url", "deye_app_id", "deye_secret", "deye_email", "deye_hash",
    "salus_email", "salus_md5", "salus_md5_old",
    "yasno_region", "yasno_dso", "yasno_city", "yasno_str_name", "yasno_house_nm",
    "alerts_token"};

// Empty when it has not been set.
static String login(const char *key) {
  Preferences p;
  String value;
  if (p.begin("logins", true) && p.isKey(key)) value = p.getString(key);
  p.end();
  return value;
}

// Password of the board's own Wi-Fi for setup by phone. Made up once per board.
static String setupPassword() {
  Preferences p;
  p.begin("setup", false);
  String password = p.isKey("password") ? p.getString("password") : String();
  if (password.length() < 8) {
    password = String(10000000 + esp_random() % 90000000);
    p.putString("password", password);
  }
  p.end();
  return password;
}

// Serial commands: "login", then a key and a value on lines of their own; and
// "logins", which tells only whether each one is set. True if it was one of them.
static bool loginCommand(const String &command, String (*readLine)()) {
  if (command == "logins") {
    for (const char *key : LOGIN_KEYS) Serial.printf("login %s: %s\n", key, login(key).length() ? "set" : "not set");
    Serial.println("OK");
    return true;
  }
  if (command != "login") return false;
  String key = readLine(), value = readLine();
  bool known = false;
  for (const char *k : LOGIN_KEYS) known |= key == k;
  Preferences p;
  bool ok = known && p.begin("logins", false) && p.putString(key.c_str(), value) == value.length();
  p.end();
  Serial.println(ok ? "OK" : "FAILED");
  return true;
}

// Amazon Root CA 1: the root of Deye Cloud's HTTPS certificate (valid until 2038).
static const char DEYE_ROOT_CA[] =
    "-----BEGIN CERTIFICATE-----\n"
    "MIIDQTCCAimgAwIBAgITBmyfz5m/jAo54vB4ikPmljZbyjANBgkqhkiG9w0BAQsF\n"
    "ADA5MQswCQYDVQQGEwJVUzEPMA0GA1UEChMGQW1hem9uMRkwFwYDVQQDExBBbWF6\n"
    "b24gUm9vdCBDQSAxMB4XDTE1MDUyNjAwMDAwMFoXDTM4MDExNzAwMDAwMFowOTEL\n"
    "MAkGA1UEBhMCVVMxDzANBgNVBAoTBkFtYXpvbjEZMBcGA1UEAxMQQW1hem9uIFJv\n"
    "b3QgQ0EgMTCCASIwDQYJKoZIhvcNAQEBBQADggEPADCCAQoCggEBALJ4gHHKeNXj\n"
    "ca9HgFB0fW7Y14h29Jlo91ghYPl0hAEvrAIthtOgQ3pOsqTQNroBvo3bSMgHFzZM\n"
    "9O6II8c+6zf1tRn4SWiw3te5djgdYZ6k/oI2peVKVuRF4fn9tBb6dNqcmzU5L/qw\n"
    "IFAGbHrQgLKm+a/sRxmPUDgH3KKHOVj4utWp+UhnMJbulHheb4mjUcAwhmahRWa6\n"
    "VOujw5H5SNz/0egwLX0tdHA114gk957EWW67c4cX8jJGKLhD+rcdqsq08p8kDi1L\n"
    "93FcXmn/6pUCyziKrlA4b9v7LWIbxcceVOF34GfID5yHI9Y/QCB/IIDEgEw+OyQm\n"
    "jgSubJrIqg0CAwEAAaNCMEAwDwYDVR0TAQH/BAUwAwEB/zAOBgNVHQ8BAf8EBAMC\n"
    "AYYwHQYDVR0OBBYEFIQYzIU07LwMlJQuCFmcx7IQTgoIMA0GCSqGSIb3DQEBCwUA\n"
    "A4IBAQCY8jdaQZChGsV2USggNiMOruYou6r4lK5IpDB/G/wkjUu0yKGX9rbxenDI\n"
    "U5PMCCjjmCXPI6T53iHTfIUJrU6adTrCC2qJeHZERxhlbI1Bjjt/msv0tadQ1wUs\n"
    "N+gDS63pYaACbvXy8MWy7Vu33PqUXHeeE6V/Uq2V8viTO96LXFvKWlJbYK8U90vv\n"
    "o/ufQJVtMVT8QtPHRh8jrdkPSHCa2XV4cdFyQzR1bldZwgJcJmApzyMZFo6IQ6XU\n"
    "5MsI+yMRQ+hDKXJioaldXgjUkK642M4UwtBV8ob2xJNDd2ZhwLnoQdeXeGADbkpy\n"
    "rqXRfboQnoZsG4q5WTP468SQvvG5\n"
    "-----END CERTIFICATE-----\n";
