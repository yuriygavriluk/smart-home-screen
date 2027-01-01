#pragma once
#include <WiFi.h>
#define HTTPC_STRICT_FOLLOW_REDIRECTS 1
struct Reply { int status = -1; std::string body, modified; };
inline std::function<Reply(const std::string &)> pcWeb;  // what the internet answers
inline std::deque<std::string> pcAsked;
inline std::string pcBody, pcToken;  // of the request being answered
struct HTTPClient {
  std::string url; Reply r; WiFiClient stream; std::map<std::string, std::string> sent;
  bool begin(const String &u) { url = u.c_str(); return true; }
  bool begin(WiFiClient &, const String &u) { return begin(u); }
  void setTimeout(int) {} void setConnectTimeout(int) {} void setFollowRedirects(int) {} void end() {}
  void collectHeaders(const char **, int) {}
  void addHeader(const String &k, const String &v) { sent[k.c_str()] = v.c_str(); }
  int GET() { pcToken = sent["X-Auth-Token"]; pcAsked.push_back(url); r = pcWeb ? pcWeb(url) : Reply(); if (r.status == 200 && r.modified.size() && sent["If-Modified-Since"] == r.modified) r = {304}; stream.data = r.body; stream.pos = 0; pcBody = ""; return r.status; }
  int POST(const String &b) { pcBody = b.c_str(); return GET(); }
  String getString() { return String(r.body.c_str()); }
  String header(const char *) { return String(r.modified.c_str()); }
  int getSize() { return (int)r.body.size(); }
  WiFiClient *getStreamPtr() { return &stream; }
};
