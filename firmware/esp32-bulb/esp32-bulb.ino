#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>

// ⚠️ EDIT THESE before flashing
const char* WIFI_SSID     = "YOUR_WIFI_NAME";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";

#define RELAY_PIN 26   // any free GPIO wired to your relay module's IN pin

WebServer server(80);

void handleControl() {
  if (!server.hasArg("plain")) {
    server.send(400, "application/json", "{\"error\":\"missing body\"}");
    return;
  }

  StaticJsonDocument<128> doc;
  DeserializationError err = deserializeJson(doc, server.arg("plain"));
  if (err) {
    server.send(400, "application/json", "{\"error\":\"invalid json\"}");
    return;
  }

  String action = doc["action"] | "";

  if (action == "on") {
    digitalWrite(RELAY_PIN, HIGH);
    server.send(200, "application/json", "{\"status\":\"on\"}");
  } else if (action == "off") {
    digitalWrite(RELAY_PIN, LOW);
    server.send(200, "application/json", "{\"status\":\"off\"}");
  } else {
    server.send(400, "application/json", "{\"error\":\"unknown action\"}");
  }
}

void handleStatus() {
  bool isOn = digitalRead(RELAY_PIN) == HIGH;
  String json = String("{\"status\":\"") + (isOn ? "on" : "off") + "\"}";
  server.send(200, "application/json", json);
}

void setup() {
  Serial.begin(115200);
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(400);
    Serial.print(".");
  }
  Serial.println();
  Serial.print("Bulb node IP: ");
  Serial.println(WiFi.localIP());
  Serial.println("^ put this in backend .env as BULB_HOST");

  server.on("/", HTTP_POST, handleControl);
  server.on("/status", HTTP_GET, handleStatus);
  server.begin();
}

void loop() {
  server.handleClient();
}
