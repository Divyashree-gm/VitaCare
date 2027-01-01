// Small helper for the Blynk HTTPS API. The same file is used in
// health_monitor and robot_wifi, because Arduino IDE needs it in each sketch.
#ifndef BLYNK_API_H
#define BLYNK_API_H

#include <Arduino.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>

// Encode text so spaces and symbols are safe inside a URL.
inline String urlEncode(const String &text) {
  static const char HEX_DIGITS[] = "0123456789ABCDEF";
  String out;
  out.reserve(text.length() * 3);
  for (size_t i = 0; i < text.length(); i++) {
    const uint8_t c = text[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      out += (char)c;
    } else {
      out += '%';
      out += HEX_DIGITS[c >> 4];
      out += HEX_DIGITS[c & 0x0F];
    }
  }
  return out;
}

// pathAndQuery example: "update?token=...&V0=1"
// This call blocks for about 1 to 2 seconds while HTTPS connects.
inline bool blynkApiGet(const String &pathAndQuery) {
  if (WiFi.status() != WL_CONNECTED) return false;

  BearSSL::WiFiClientSecure client;
  // Encrypted, but the server certificate is not checked. Acceptable for a
  // prototype. Use client.setTrustAnchors() for anything beyond that.
  client.setInsecure();
  client.setTimeout(5000);

  HTTPClient http;
  http.setTimeout(5000);
  const String url = String("https://") + BLYNK_API_HOST +
                     "/external/api/" + pathAndQuery;
  if (!http.begin(client, url)) return false;
  const int code = http.GET();
  http.end();

  if (code != HTTP_CODE_OK) {
    Serial.print(F("Blynk API error: "));
    Serial.println(code);
  }
  return code == HTTP_CODE_OK;
}

#endif
