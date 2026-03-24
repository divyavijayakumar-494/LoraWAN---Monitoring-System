#include <SPI.h>
#include <LoRa.h>
#include <ESP8266WiFi.h>
#include <WiFiManager.h>
#include <ArduinoIoTCloud.h>
#include <Arduino_ConnectionHandler.h>

// ── LoRa pins ────────────────────────────────────────────────
#define SS D8
#define RST D0
#define DIO0 D2

// ── LED ─────────────────────────────────────────────────────
#define LED_PIN LED_BUILTIN  // D4 (ACTIVE LOW)

// ── LED STATES (PRIORITY BASED) ─────────────────────────────
enum LedMode {
  LED_LORA_ERROR = 0,
  LED_AP_MODE,
  LED_WIFI_LOST,
  LED_WIFI_CONNECTED,
};

LedMode currentMode = LED_WIFI_CONNECTED;

// LED variables
unsigned long previousMillis = 0;
int fadeValue = 0;
bool fadeDirection = true;

// LoRa blink event
bool loraBlinkEvent = false;
unsigned long loraBlinkStart = 0;
int loraBlinkCount = 0;

// ── Arduino IoT Cloud credentials ───────────────────────────
#define DEVICE_ID "6df70d87-9372-4514-aa6c-8250af035f0f"
#define SECRET_KEY "XV22Ve?LXiu#dE7XNA5Fbjn4p"

unsigned long lastPacketTime = 0;
const unsigned long NODE_TIMEOUT = 10000;

bool lora_status;

// ── Cloud variables ──────────────────────────────────────────
float temperature;
float humidity;
float latitude;
float longitude;
float altitude;
float speed_kmph;
bool gps_fix;
int last_rssi;
CloudLocation location;

// ── Connection handler ──────────────────────────────────────
WiFiConnectionHandler ArduinoIoTPreferredConnection("", "");

// ── LED CONTROL FUNCTION ─────────────────────────────────────
void updateLED() {
  unsigned long now = millis();

  // 🔥 LoRa receive override
  if (loraBlinkEvent) {
    if (now - loraBlinkStart >= 100) {
      loraBlinkStart = now;
      digitalWrite(LED_PIN, !digitalRead(LED_PIN));
      loraBlinkCount++;

      if (loraBlinkCount >= 4) {
        loraBlinkEvent = false;
        loraBlinkCount = 0;
      }
    }
    return;
  }

  switch (currentMode) {

    case LED_LORA_ERROR:
      if (now - previousMillis >= 100) {
        previousMillis = now;
        digitalWrite(LED_PIN, !digitalRead(LED_PIN));
      }
      break;

    case LED_AP_MODE:
      if (now - previousMillis >= 500) {
        previousMillis = now;
        digitalWrite(LED_PIN, !digitalRead(LED_PIN));
      }
      break;

    case LED_WIFI_LOST:
      if (now - previousMillis >= 20) {
        previousMillis = now;

        if (fadeDirection) fadeValue += 5;
        else fadeValue -= 5;

        if (fadeValue >= 1023) fadeDirection = false;
        if (fadeValue <= 0) fadeDirection = true;

        analogWrite(LED_PIN, 1023 - fadeValue);
      }
      break;

    case LED_WIFI_CONNECTED:
      digitalWrite(LED_PIN, LOW); // ON
      break;
  }
}

// ── Trigger LoRa blink ──────────────────────────────────────
void triggerLoRaBlink() {
  loraBlinkEvent = true;
  loraBlinkStart = millis();
  loraBlinkCount = 0;
}

// ── Payload parser ───────────────────────────────────────────
bool parsePayload(const String &payload) {
  auto extractFloat = [&](const String &key) -> float {
    int idx = payload.indexOf(key);
    if (idx == -1) return 0.0;
    int start = idx + key.length();
    int end = payload.indexOf(',', start);
    return ((end == -1) ? payload.substring(start)
                        : payload.substring(start, end)).toFloat();
  };

  auto extractInt = [&](const String &key) -> int {
    int idx = payload.indexOf(key);
    if (idx == -1) return 0;
    int start = idx + key.length();
    int end = payload.indexOf(',', start);
    return ((end == -1) ? payload.substring(start)
                        : payload.substring(start, end)).toInt();
  };

  if (!payload.startsWith("T:")) return false;

  temperature = extractFloat("T:");
  humidity = extractFloat("H:");
  latitude = extractFloat("LA:");
  longitude = extractFloat("LO:");
  altitude = extractFloat("AL:");
  speed_kmph = extractFloat("SP:");
  gps_fix = (extractInt("FX:") == 1);

  return true;
}

// ── Cloud setup ─────────────────────────────────────────────
void setupCloudProperties() {
  ArduinoCloud.setBoardId(DEVICE_ID);
  ArduinoCloud.setSecretDeviceKey(SECRET_KEY);

  ArduinoCloud.addProperty(temperature, READ, ON_CHANGE, NULL);
  ArduinoCloud.addProperty(humidity, READ, ON_CHANGE, NULL);
  ArduinoCloud.addProperty(location, READ, ON_CHANGE, NULL);
  ArduinoCloud.addProperty(altitude, READ, ON_CHANGE, NULL);
  ArduinoCloud.addProperty(speed_kmph, READ, ON_CHANGE, NULL);
  ArduinoCloud.addProperty(gps_fix, READ, ON_CHANGE, NULL);
  ArduinoCloud.addProperty(last_rssi, READ, ON_CHANGE, NULL);
  ArduinoCloud.addProperty(lora_status, READ, ON_CHANGE, NULL);
}

// ── SETUP ───────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH); // OFF

  // WiFi Manager
  WiFiManager wm;
  wm.setConfigPortalTimeout(180);

  bool connected = wm.autoConnect("LoRa-Receiver-Setup", "12345678");

  if (!connected) {
    currentMode = LED_AP_MODE;
  } else {
    currentMode = LED_WIFI_CONNECTED;
  }

  // Cloud
  setupCloudProperties();
  ArduinoCloud.begin(ArduinoIoTPreferredConnection);

  // LoRa
  LoRa.setPins(SS, RST, DIO0);

  if (LoRa.begin(433E6)) {
    Serial.println("LoRa OK");
  } else {
    Serial.println("LoRa FAILED");
    currentMode = LED_LORA_ERROR;
  }
}

// ── LOOP ────────────────────────────────────────────────────
void loop() {

  ArduinoCloud.update();

  updateLED();

  // WiFi status (do not override LoRa error)
  if (currentMode != LED_LORA_ERROR) {
    if (WiFi.status() != WL_CONNECTED) {
      currentMode = LED_WIFI_LOST;
    } else {
      currentMode = LED_WIFI_CONNECTED;
    }
  }

  int packetSize = LoRa.parsePacket();

  if (packetSize) {
    triggerLoRaBlink();

    String incoming = "";
    while (LoRa.available()) {
      incoming += (char)LoRa.read();
    }

    lastPacketTime = millis();
    lora_status = true;
    last_rssi = LoRa.packetRssi();

    Serial.println(incoming);

    if (parsePayload(incoming)) {
      location = { latitude, longitude };
    }
  }

  if (millis() - lastPacketTime > NODE_TIMEOUT) {
    lora_status = false;
  }
}
