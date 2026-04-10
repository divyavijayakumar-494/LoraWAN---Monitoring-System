
#include <SPI.h>
#include <LoRa.h>
#include <ESP8266WiFi.h>
#include <WiFiManager.h>
#include <ArduinoIoTCloud.h>
#include <Arduino_ConnectionHandler.h>

// ── LoRa pins ────────────────────────────────────────────────
#define SS   D8
#define RST  D0
#define DIO0 D2

// ── LED ──────────────────────────────────────────────────────
#define LED_PIN LED_BUILTIN

enum LedMode { LED_LORA_ERROR=0, LED_AP_MODE, LED_WIFI_LOST, LED_WIFI_CONNECTED };
LedMode currentMode = LED_WIFI_CONNECTED;
unsigned long previousMillis = 0;
int fadeValue = 0;
bool fadeDirection = true;
bool loraBlinkEvent = false;
unsigned long loraBlinkStart = 0;
int loraBlinkCount = 0;

// ── Credentials ───────────────────────────────────────────────
#define DEVICE_ID  "6df70d87-9372-4514-aa6c-8250af035f0f"
#define SECRET_KEY "XV22Ve?LXiu#dE7XNA5Fbjn4p"
#define TELEGRAM_USER "@Karishma_MM" 

// ── Thresholds ────────────────────────────────────────────────
#define TEMP_LOW  2.0
#define TEMP_HIGH 8.0
#define ALERT_INTERVAL 60000UL

// ── Cloud variables ───────────────────────────────────────────
float temperature, humidity, latitude, longitude, altitude, speed_kmph;
bool gps_fix;
int last_rssi;
bool lora_status = false;
CloudLocation location;

// ── LoRa / alert state ────────────────────────────────────────
unsigned long lastPacketTime = 0;
const unsigned long NODE_TIMEOUT = 10000;
unsigned long lastAlertSentTime = 0;
bool alertActive = false;

// ── Pending Telegram queue ────────────────────────────────────
bool pendingAlert = false;
String pendingAlertMsg = "";

// ── Connection handler ────────────────────────────────────────
WiFiConnectionHandler ArduinoIoTPreferredConnection("", "");

// ── LED CONTROL ──────────────────────────────────────────────
void updateLED() {
  unsigned long now = millis();
  if (loraBlinkEvent) {
    if (now - loraBlinkStart >= 100) {
      loraBlinkStart = now;
      digitalWrite(LED_PIN, !digitalRead(LED_PIN));
      if (++loraBlinkCount >= 4) { loraBlinkEvent = false; loraBlinkCount = 0; }
    }
    return;
  }
  switch (currentMode) {
    case LED_LORA_ERROR:
      if (now - previousMillis >= 100) { previousMillis = now; digitalWrite(LED_PIN, !digitalRead(LED_PIN)); }
      break;
    case LED_AP_MODE:
      if (now - previousMillis >= 500) { previousMillis = now; digitalWrite(LED_PIN, !digitalRead(LED_PIN)); }
      break;
    case LED_WIFI_LOST:
      if (now - previousMillis >= 20) {
        previousMillis = now;
        if (fadeDirection) fadeValue += 5; else fadeValue -= 5;
        if (fadeValue >= 1023) fadeDirection = false;
        if (fadeValue <= 0)     fadeDirection = true;
        analogWrite(LED_PIN, 1023 - fadeValue);
      }
      break;
    case LED_WIFI_CONNECTED:
      digitalWrite(LED_PIN, LOW);
      break;
  }
}

void triggerLoRaBlink() {
  loraBlinkEvent = true;
  loraBlinkStart = millis();
  loraBlinkCount = 0;
}

// ── PAYLOAD PARSER ───────────────────────────────────────────
bool parsePayload(const String &payload) {
  auto extractFloat = [&](const String &key) -> float {
    int idx = payload.indexOf(key); if (idx == -1) return 0.0;
    int start = idx + key.length(), end = payload.indexOf(',', start);
    return ((end == -1) ? payload.substring(start) : payload.substring(start, end)).toFloat();
  };
  auto extractInt = [&](const String &key) -> int {
    int idx = payload.indexOf(key); if (idx == -1) return 0;
    int start = idx + key.length(), end = payload.indexOf(',', start);
    return ((end == -1) ? payload.substring(start) : payload.substring(start, end)).toInt();
  };
  if (!payload.startsWith("T:")) return false;
  temperature = extractFloat("T:")-25;
  humidity    = extractFloat("H:");
  latitude    = extractFloat("LA:");
  longitude   = extractFloat("LO:");
  altitude    = extractFloat("AL:");
  speed_kmph  = extractFloat("SP:");
  gps_fix     = (extractInt("FX:") == 1);
  return true;
}

// ── CLOUD PROPERTIES ─────────────────────────────────────────
void setupCloudProperties() {
  ArduinoCloud.setBoardId(DEVICE_ID);
  ArduinoCloud.setSecretDeviceKey(SECRET_KEY);
  ArduinoCloud.addProperty(temperature, READ, ON_CHANGE, NULL);
  ArduinoCloud.addProperty(humidity,    READ, ON_CHANGE, NULL);
  ArduinoCloud.addProperty(location,    READ, ON_CHANGE, NULL);
  ArduinoCloud.addProperty(altitude,    READ, ON_CHANGE, NULL);
  ArduinoCloud.addProperty(speed_kmph,  READ, ON_CHANGE, NULL);
  ArduinoCloud.addProperty(gps_fix,     READ, ON_CHANGE, NULL);
  ArduinoCloud.addProperty(last_rssi,   READ, ON_CHANGE, NULL);
  ArduinoCloud.addProperty(lora_status, READ, ON_CHANGE, NULL);
}

// ── CALLMEBOT TELEGRAM FUNCTION (LIGHTWEIGHT) ────────────────
bool sendTelegram(String msg) {
  if (WiFi.status() != WL_CONNECTED) return false;

  WiFiClient client; // Port 80, non-secure to save RAM
  const char* host = "api.callmebot.com";

  if (!client.connect(host, 80)) {
    Serial.println(F("[CallMeBot] Connection Failed"));
    return false;
  }

  msg.replace(" ", "+");
  msg.replace("\n", "%0A");

  String url = "/text.php?user=" + String(TELEGRAM_USER) + "&text=" + msg;

  client.print(String("GET ") + url + " HTTP/1.1\r\n" +
               "Host: " + host + "\r\n" +
               "Connection: close\r\n\r\n");

  unsigned long timeout = millis();
  while (client.available() == 0) {
    if (millis() - timeout > 5000) { client.stop(); return false; }
  }

  Serial.println(F("[CallMeBot] Sent Successfully"));
  client.stop();
  return true;
}

void checkAndQueueAlert() {
  unsigned long now = millis();
  bool outOfRange = (temperature < TEMP_LOW || temperature > TEMP_HIGH);
  
  if (!outOfRange) { 
    alertActive = false; 
    return; 
  }
  
  if (alertActive && (now - lastAlertSentTime < ALERT_INTERVAL)) return;
  if (pendingAlert) return;

  String direction = (temperature < TEMP_LOW) ? "LOW" : "HIGH";
  pendingAlertMsg  = "Temp Alert: " + direction + " (" + String(temperature, 1) + "C)";
  pendingAlert = true;
}

void flushPendingTelegram() {
  if (!pendingAlert) return;
  if (WiFi.status() != WL_CONNECTED) return;

  if (sendTelegram(pendingAlertMsg)) {
    lastAlertSentTime = millis();
    alertActive  = true;
    pendingAlert = false;
  } else {
    Serial.println(F("[Telegram] Retrying next loop..."));
  }
}

// ── SETUP ─────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);

  WiFiManager wm;
  wm.setConfigPortalTimeout(180);
  bool connected = wm.autoConnect("LoRa-Receiver-Setup", "12345678");
  currentMode = connected ? LED_WIFI_CONNECTED : LED_AP_MODE;

  setupCloudProperties();
  ArduinoCloud.begin(ArduinoIoTPreferredConnection);

  LoRa.setPins(SS, RST, DIO0);
  if (LoRa.begin(433E6)) {
    Serial.println(F("LoRa OK"));
  } else {
    Serial.println(F("LoRa FAILED"));
    currentMode = LED_LORA_ERROR;
  }

  // 1. BOOT ALERT
  if (WiFi.status() == WL_CONNECTED) {
    sendTelegram("LoRa Receiver Online");
  }
}

// ── LOOP ──────────────────────────────────────────────────────
void loop() {
  // Always try to clear alerts first
  flushPendingTelegram();

  // Cloud updates
  ArduinoCloud.update();
  updateLED();

  if (currentMode != LED_LORA_ERROR) {
    currentMode = (WiFi.status() != WL_CONNECTED) ? LED_WIFI_LOST : LED_WIFI_CONNECTED;
  }

  // Handle LoRa Packets
  int packetSize = LoRa.parsePacket();
  if (packetSize) {
    triggerLoRaBlink();
    String incoming = "";
    while (LoRa.available()) incoming += (char)LoRa.read();

    lastPacketTime = millis();
    lora_status = true;
    last_rssi = LoRa.packetRssi();
    Serial.print("Raw: ");
    Serial.println(incoming);
    
    Serial.print("Calibrated: ");
    Serial.printf(
  "T:%.2f, H:%.2f, LA:%.6f, LO:%.6f, AL:%.2f, SP:%.2f\n",
   temperature,humidity,latitude,longitude,altitude,speed_kmph
);
Serial.println("");
    if (parsePayload(incoming)) {
      location = { latitude, longitude };
      checkAndQueueAlert(); 
    }
  }

  lora_status = (millis() - lastPacketTime <= NODE_TIMEOUT);
}
