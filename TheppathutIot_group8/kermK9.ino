/*
 * ESP32 Rain Detector + Blynk IoT
 * ------------------------------------------------------------
 * Rain sensor DO -> GPIO 26 | VCC -> 3V3 | GND -> GND | AO -> (not used)
 *
 * Blynk Datastreams (Virtual Pins):
 *   V0 : Integer (0-1)  -> 1 = raining, 0 = no rain   (LED / Switch widget)
 *   V1 : String         -> status text for a Label widget
 * Blynk Event:
 *   Event Code = rain_alert  (enable Notifications)
 */

// ===== 1) Blynk template info (copy from Blynk Console) =====
#define BLYNK_TEMPLATE_ID   "TMPLxxxxxxxx"
#define BLYNK_TEMPLATE_NAME "Rain Sensor"
#define BLYNK_AUTH_TOKEN    "Q_v2VXxaQPSCV5mVM4btU_60Gmck96F-"

#define BLYNK_PRINT Serial   // print Blynk debug to Serial Monitor

// ===== 2) Libraries =====
#include <WiFi.h>
#include <BlynkSimpleEsp32.h>

// ===== 3) User settings =====
const char* WIFI_SSID = "PSUWIT WIFI";
const char* WIFI_PASS = "";


const uint8_t RAIN_PIN = 26;

// Most rain sensor modules output LOW when wet, HIGH when dry.
// If your module is the opposite, change this to HIGH.
const int RAIN_ACTIVE_LEVEL = LOW;

const unsigned long DEBOUNCE_MS       = 2000;   // reading must stay stable this long
const unsigned long WIFI_RETRY_MS     = 10000;  // retry WiFi every 10 s
const unsigned long CLOUD_RETRY_MS    = 5000;   // retry Blynk every 5 s
const unsigned long CLOUD_TIMEOUT_MS  = 3000;   // max wait for Blynk.connect()

// ===== 4) State variables =====
bool rainingState   = false;  // confirmed (debounced) state
bool lastRawRain    = false;  // last raw reading
unsigned long rawChangedAt = 0;

bool statusPending  = true;   // status needs to be sent to Blynk
bool notifyPending  = false;  // rain notification needs to be sent

unsigned long lastWifiTry  = 0;
unsigned long lastBlynkTry = 0;

// ===== 5) Helpers =====
bool readRawRain() {
  return digitalRead(RAIN_PIN) == RAIN_ACTIVE_LEVEL;
}

void sendStatusToBlynk() {
  Blynk.virtualWrite(V0, rainingState ? 1 : 0);
  Blynk.virtualWrite(V1, rainingState ? "Raining" : "No rain");
  statusPending = false;
  Serial.printf("[Blynk] Status sent: %s\n", rainingState ? "Raining" : "No rain");

  if (rainingState && notifyPending) {
    Blynk.logEvent("rain_alert", "Rain detected!");
    notifyPending = false;
    Serial.println("[Blynk] Notification sent");
  }
}

// Called automatically every time Blynk (re)connects
BLYNK_CONNECTED() {
  statusPending = true;   // push the current state right away
}

void updateRainState() {
  bool raw = readRawRain();
  unsigned long now = millis();

  if (raw != lastRawRain) {          // reading changed -> restart debounce timer
    lastRawRain  = raw;
    rawChangedAt = now;
  }

  if (raw != rainingState && (now - rawChangedAt) >= DEBOUNCE_MS) {
    rainingState  = raw;
    statusPending = true;
    notifyPending = rainingState;    // notify only when rain starts
    Serial.printf("[Sensor] State changed: %s\n", rainingState ? "Raining" : "No rain");
  }
}

void maintainConnections() {
  unsigned long now = millis();

  if (WiFi.status() != WL_CONNECTED) {
    if (now - lastWifiTry >= WIFI_RETRY_MS || lastWifiTry == 0) {
      lastWifiTry = now;
      Serial.println("[WiFi] Reconnecting...");
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASS);
    }
    return;
  }

  if (!Blynk.connected()) {
    if (now - lastBlynkTry >= CLOUD_RETRY_MS || lastBlynkTry == 0) {
      lastBlynkTry = now;
      Serial.println("[Blynk] Connecting...");
      Blynk.connect(CLOUD_TIMEOUT_MS);
    }
    return;
  }

  Blynk.run();
}

// ===== 6) setup() - only once in the whole sketch =====
void setup() {
  Serial.begin(115200);
  delay(500);

  pinMode(RAIN_PIN, INPUT);

  lastRawRain  = readRawRain();
  rainingState = lastRawRain;      // start with the real current state
  notifyPending = false;           // no alert for rain already present at boot

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  Blynk.config(BLYNK_AUTH_TOKEN);  // non-blocking setup; connection handled in loop()
}

// ===== 7) loop() - only once in the whole sketch =====
void loop() {
  updateRainState();
  maintainConnections();

  if (statusPending && Blynk.connected()) {
    sendStatusToBlynk();
  }
}
