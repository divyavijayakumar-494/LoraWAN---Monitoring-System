
#include <SPI.h>
#include <LoRa.h>
#include <DHT.h>
#include <TinyGPSPlus.h>
#include <HardwareSerial.h>

// ── LoRa Pins (ESP32) ─────────────────────────
#define SS   5
#define RST  14
#define DIO0 26

// ── DHT ───────────────────────────────────────
#define DHT_PIN  4
#define DHT_TYPE DHT11
DHT dht(DHT_PIN, DHT_TYPE);

// ── GPS ───────────────────────────────────────
#define GPS_RX 16
#define GPS_TX 17
HardwareSerial gpsSerial(2);
TinyGPSPlus gps;

// ── LED ───────────────────────────────────────
#define LED_PIN 2  // ESP32 built-in LED

// ── Timing ────────────────────────────────────
unsigned long lastSend = 0;

// ── LED Helpers ───────────────────────────────
void blinkFast() {
  // Non-blocking fast blink (error state) — called repeatedly in a while(1)
  digitalWrite(LED_PIN, HIGH);
  delay(100);
  digitalWrite(LED_PIN, LOW);
  delay(100);
}

void blinkTwice() {
  // Two quick blinks on data send, then restore LED ON
  for (int i = 0; i < 2; i++) {
    digitalWrite(LED_PIN, LOW);   // OFF
    delay(80);
    digitalWrite(LED_PIN, HIGH);  // ON
    delay(80);
  }
  // LED stays ON (normal state) after blinking
}

void setup() {
  Serial.begin(115200);

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);  

  // DHT
  dht.begin();

  // GPS
  gpsSerial.begin(9600, SERIAL_8N1, GPS_RX, GPS_TX);

  // LoRa
  LoRa.setPins(SS, RST, DIO0);

  if (!LoRa.begin(433E6)) {
    Serial.println("LoRa init failed!");
    while (1) {
      blinkFast();  
    }
  }

  digitalWrite(LED_PIN, HIGH);  
  Serial.println("LoRa Transmitter Ready");
}

// ── Read GPS ──────────────────────────────────
void readGPS() {
  unsigned long start = millis();
  while (millis() - start < 1000) {
    while (gpsSerial.available()) {
      gps.encode(gpsSerial.read());
    }
  }
}

// ── Build Payload ─────────────────────────────
String buildPayload(float temp, float hum) {
  String payload = "";

  payload += "T:" + String(temp, 1);
  payload += ",H:" + String(hum, 1);

  if (gps.location.isValid()) {
    payload += ",LA:" + String(gps.location.lat(), 6);
    payload += ",LO:" + String(gps.location.lng(), 6);
  } else {
    payload += ",LA:0.0,LO:0.0";
  }

  if (gps.altitude.isValid()) {
    payload += ",AL:" + String(gps.altitude.meters(), 1);
  } else {
    payload += ",AL:0.0";
  }

  if (gps.speed.isValid()) {
    payload += ",SP:" + String(gps.speed.kmph(), 1);
  } else {
    payload += ",SP:0.0";
  }

  payload += ",FX:";
  payload += (gps.location.isValid() ? "1" : "0");

  return payload;
}

void loop() {
  readGPS();

  if (millis() - lastSend > 5000) {
    lastSend = millis();

    float hum  = dht.readHumidity();
    float temp = dht.readTemperature();

    if (isnan(hum) || isnan(temp)) {
      temp = -99;
      hum  = -99;
    }

    String data = buildPayload(temp, hum);
    Serial.println("Sending: " + data);

    LoRa.beginPacket();
    LoRa.print(data);
    LoRa.endPacket();

    blinkTwice(); 
  }
}
