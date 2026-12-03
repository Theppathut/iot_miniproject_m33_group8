/*
 * ESP32 Rain Detector - Standalone (no Blynk)
 * ------------------------------------------------------------
 * Rain sensor DO -> GPIO 26 | VCC -> 3V3 | GND -> GND | AO -> (not used)
 * Optional: active buzzer (+) -> GPIO 25, (-) -> GND
 * Built-in LED (GPIO 2) lights up while it is raining.
 *
 * Outputs:
 *   - Serial Monitor (115200)
 *   - Built-in LED (and buzzer, if connected)
 *   - Optional local web page: open http://<ESP32-IP>/ from a phone/PC
 *     on the same Wi-Fi. Set USE_WEBPAGE to 0 to run with no Wi-Fi at all.
 */

#define USE_WEBPAGE 1     // 1 = show status on a local web page, 0 = no Wi-Fi

const uint8_t RAIN_PIN   = 26;
const uint8_t LED_PIN    = 2;    // built-in LED on most ESP32 dev boards
const uint8_t BUZZER_PIN = 25;   // optional active buzzer

// Most rain sensor modules output LOW when wet, HIGH when dry.
// If your module is the opposite, change this to HIGH.
const int RAIN_ACTIVE_LEVEL = LOW;

const unsigned long DEBOUNCE_MS = 2000;   // reading must stay stable this long

#if USE_WEBPAGE
#include <WiFi.h>
#include <WebServer.h>

const char* WIFI_SSID = "YOUR_WIFI_NAME";
const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";
const unsigned long WIFI_RETRY_MS = 10000;

WebServer server(80);
unsigned long lastWifiTry = 0;
#endif

bool rainingState = false;   // confirmed (debounced) state
bool lastRawRain  = false;
unsigned long rawChangedAt = 0;
unsigned long rainStartedAt = 0;

bool readRawRain() {
  return digitalRead(RAIN_PIN) == RAIN_ACTIVE_LEVEL;
}

void beep(int times) {
  for (int i = 0; i < times; i++) {
    digitalWrite(BUZZER_PIN, HIGH);
    delay(120);
    digitalWrite(BUZZER_PIN, LOW);
    delay(120);
  }
}

#if USE_WEBPAGE
void handleRoot() {
  String html = "<!DOCTYPE html><html><head><meta charset='utf-8'>"
                "<meta name='viewport' content='width=device-width,initial-scale=1'>"
                "<meta http-equiv='refresh' content='3'>"
                "<title>Rain Sensor</title>"
                "<style>body{font-family:sans-serif;text-align:center;padding-top:60px;"
                "color:#fff;background:";
  html += rainingState ? "#1565c0" : "#2e7d32";
  html += "}h1{font-size:3em}</style></head><body><h1>";
  html += rainingState ? "ฝนตก" : "ไม่มีฝน";
  html += "</h1><p>";
  if (rainingState) {
    html += "ตกมาแล้ว ";
    html += String((millis() - rainStartedAt) / 1000);
    html += " วินาที";
  }
  html += "</p></body></html>";
  server.send(200, "text/html; charset=utf-8", html);
}

void maintainWifi() {
  if (WiFi.status() == WL_CONNECTED) return;
  unsigned long now = millis();
  if (now - lastWifiTry >= WIFI_RETRY_MS) {
    lastWifiTry = now;
    Serial.println("[WiFi] Reconnecting...");
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASS);
  }
}
#endif

void updateRainState() {
  bool raw = readRawRain();
  unsigned long now = millis();

  if (raw != lastRawRain) {          // reading changed -> restart debounce timer
    lastRawRain  = raw;
    rawChangedAt = now;
  }

  if (raw != rainingState && (now - rawChangedAt) >= DEBOUNCE_MS) {
    rainingState = raw;
    digitalWrite(LED_PIN, rainingState ? HIGH : LOW);
    if (rainingState) {
      rainStartedAt = now;
      Serial.println("[Sensor] RAINING");
      beep(3);
    } else {
      Serial.println("[Sensor] No rain");
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);

  pinMode(RAIN_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  lastRawRain  = readRawRain();
  rainingState = lastRawRain;
  rainStartedAt = millis();
  digitalWrite(LED_PIN, rainingState ? HIGH : LOW);

#if USE_WEBPAGE
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  lastWifiTry = millis();

  server.on("/", handleRoot);
  server.begin();

  Serial.print("[WiFi] Connecting");
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("[WiFi] Open this address: http://");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("[WiFi] Not connected yet - will keep retrying");
  }
#endif

  Serial.println(rainingState ? "[Sensor] Start: RAINING" : "[Sensor] Start: No rain");
}

void loop() {
  updateRainState();

#if USE_WEBPAGE
  maintainWifi();
  server.handleClient();
#endif
}
