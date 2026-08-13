#include "network.h"
#include "config.h"
#include <WiFi.h>
#include <HTTPClient.h>

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(400);
    Serial.print(".");
  }
  Serial.println();
  Serial.print("Connected, IP: ");
  Serial.println(WiFi.localIP());
}


bool verifyFace(camera_fb_t* fb) {
  if (WiFi.status() != WL_CONNECTED) return false;

  HTTPClient http;
  String url = String(BACKEND_URL) + "/verify-face";
  http.begin(url);

  String boundary = "----ESP32Boundary7MA4YWxk";
  http.addHeader("Content-Type", "multipart/form-data; boundary=" + boundary);

  String head = "--" + boundary + "\r\n"
    "Content-Disposition: form-data; name=\"image\"; filename=\"frame.jpg\"\r\n"
    "Content-Type: image/jpeg\r\n\r\n";
  String tail = "\r\n--" + boundary + "--\r\n";

  size_t totalLen = head.length() + fb->len + tail.length();
  uint8_t* body = (uint8_t*)malloc(totalLen);
  if (!body) {
    http.end();
    return false;
  }

  memcpy(body, head.c_str(), head.length());
  memcpy(body + head.length(), fb->buf, fb->len);
  memcpy(body + head.length() + fb->len, tail.c_str(), tail.length());

  int httpCode = http.POST(body, totalLen);
  free(body);

  bool matched = false;
  if (httpCode == 200) {
    String response = http.getString();
    // Expecting: {"match": true, "similarity": 98.7}
    matched = response.indexOf("\"match\":true") != -1 ||
              response.indexOf("\"match\": true") != -1;
    Serial.println("verify-face response: " + response);
  } else {
    Serial.printf("verify-face HTTP error: %d\n", httpCode);
  }

  http.end();
  return matched;
}

// Two-field multipart body (image + audio) for /assistant.
bool sendAssistantRequest(camera_fb_t* fb, const uint8_t* audio, size_t audioLength,
                            uint8_t** replyAudio, size_t* replyLength) {
  if (WiFi.status() != WL_CONNECTED) return false;

  HTTPClient http;
  String url = String(BACKEND_URL) + "/assistant";
  http.begin(url);

  String boundary = "----ESP32Boundary7MA4YWxk";
  http.addHeader("Content-Type", "multipart/form-data; boundary=" + boundary);

  String imageHead = "--" + boundary + "\r\n"
    "Content-Disposition: form-data; name=\"image\"; filename=\"frame.jpg\"\r\n"
    "Content-Type: image/jpeg\r\n\r\n";

  String audioHead = "\r\n--" + boundary + "\r\n"
    "Content-Disposition: form-data; name=\"audio\"; filename=\"command.wav\"\r\n"
    "Content-Type: audio/wav\r\n\r\n";

  String tail = "\r\n--" + boundary + "--\r\n";

  size_t totalLen = imageHead.length() + fb->len + audioHead.length() +
                      audioLength + tail.length();
  uint8_t* body = (uint8_t*)malloc(totalLen);
  if (!body) {
    http.end();
    return false;
  }

  size_t offset = 0;
  memcpy(body + offset, imageHead.c_str(), imageHead.length()); offset += imageHead.length();
  memcpy(body + offset, fb->buf, fb->len);                       offset += fb->len;
  memcpy(body + offset, audioHead.c_str(), audioHead.length());  offset += audioHead.length();
  memcpy(body + offset, audio, audioLength);                     offset += audioLength;
  memcpy(body + offset, tail.c_str(), tail.length());

  int httpCode = http.POST(body, totalLen);
  free(body);

  bool success = false;
  if (httpCode == 200) {
    WiFiClient* stream = http.getStreamPtr();
    int len = http.getSize();
    if (len > 0) {
      *replyAudio = (uint8_t*)malloc(len);
      if (*replyAudio) {
        int readBytes = stream->readBytes(*replyAudio, len);
        *replyLength = readBytes;
        success = true;
      }
    }
  } else {
    Serial.printf("assistant HTTP error: %d\n", httpCode);
  }

  http.end();
  return success;
}