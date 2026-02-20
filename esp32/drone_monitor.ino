/*
 * 🚁 Drone Gas Monitoring – ESP32
 *
 * Hardware:
 *   MQ2  → Pin 34  (Smoke, LPG, CH4, C3H8, H2)
 *   MQ7  → Pin 35  (CO)
 *
 * What it does:
 *   1. Reads sensors every 2 seconds
 *   2. Prints JSON to Serial (for debugging)
 *   3. POSTs JSON to FastAPI backend over WiFi
 *
 * ⚠️  Change these before uploading:
 *   - WIFI_SSID
 *   - WIFI_PASS
 *   - SERVER_URL  (your deployed backend)
 */

#include <WiFi.h>
#include <HTTPClient.h>

// ── Pins (your actual wiring) ───────────────────────────
#define MQ2_PIN  34
#define MQ7_PIN  35   // MQ7 for CO

// ── WiFi ────────────────────────────────────────────────
const char* WIFI_SSID = "YOUR_WIFI_NAME";
const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";

// ── Backend endpoint ────────────────────────────────────
// If running on same network: "http://192.168.x.x:8000/drone-data"
// If deployed:                "https://your-server.com/drone-data"
const char* SERVER_URL = "http://YOUR_BACKEND_IP:8000/drone-data";

// ── Sensor conversion ───────────────────────────────────
float convertToPPM(int analogValue) {
  float voltage = analogValue * (3.3 / 4095.0);
  float ppm = (voltage / 3.3) * 100;   // scale 0–100 ppm
  return ppm;
}

// ── Setup ───────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n[DRONE] Booting...");

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("[WIFI] Connecting");

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 40) {
    delay(500);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println();
    Serial.print("[WIFI] Connected – IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\n[WIFI] Failed – will retry in loop");
  }
}

// ── Main Loop ───────────────────────────────────────────
void loop() {

  int mq2Raw = analogRead(MQ2_PIN);
  int mq7Raw = analogRead(MQ7_PIN);

  float smoke = convertToPPM(mq2Raw) * 1.2;
  float lpg   = convertToPPM(mq2Raw) * 0.6;
  float ch4   = convertToPPM(mq2Raw) * 0.4;
  float c3h8  = convertToPPM(mq2Raw) * 0.5;
  float h2    = convertToPPM(mq2Raw) * 0.3;
  float co    = convertToPPM(mq7Raw);

  // Build JSON
  String json = "{";
  json += "\"smoke\":" + String(smoke, 2) + ",";
  json += "\"lpg\":"   + String(lpg, 2)   + ",";
  json += "\"ch4\":"   + String(ch4, 2)   + ",";
  json += "\"c3h8\":"  + String(c3h8, 2)  + ",";
  json += "\"h2\":"    + String(h2, 2)    + ",";
  json += "\"co\":"    + String(co, 2);
  json += "}";

  // Print to Serial (debugging)
  Serial.println(json);

  // Send to backend over WiFi
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    http.begin(SERVER_URL);
    http.addHeader("Content-Type", "application/json");

    int code = http.POST(json);

    if (code > 0) {
      Serial.println("[POST] OK – " + String(code));
    } else {
      Serial.println("[POST] FAIL – " + http.errorToString(code));
    }

    http.end();
  } else {
    Serial.println("[WIFI] Disconnected – reconnecting...");
    WiFi.reconnect();
  }

  delay(2000);
}
