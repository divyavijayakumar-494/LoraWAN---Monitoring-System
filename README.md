# 📡 LoRa-Based Environmental Monitoring System

A long-range IoT system using **LoRa (SX1278)** for wireless communication and **ESP32 / ESP8266** for processing and cloud integration.

---

## 🚀 Features

- 📡 Long-range communication using LoRa (433 MHz)  
- 🌡️ Temperature & Humidity monitoring (DHT11)  
- 📍 GPS tracking (NEO-6M)  
- ☁️ Arduino IoT Cloud integration  
- 💡 Smart LED status indication  
- 🔁 WiFi auto configuration using WiFiManager  

---

## 🧩 System Architecture

```
[Transmitter Node] ---> LoRa ---> [Receiver Node] ---> WiFi ---> Arduino Cloud ---> Dashboard
(ESP32 + Sensors)                      (ESP8266)
```

---
# 🔌 Transmitter Node (ESP32)

## 📦 Components

- ESP32  
- SX1278 LoRa Module  
- DHT11 Sensor  
- NEO-6M GPS  



## 🔗 Circuit Connections

### 📡 LoRa → ESP32

| LoRa Pin | ESP32 Pin |
|----------|----------|
| NSS (CS) | GPIO 5 |
| RST      | GPIO 14 |
| DIO0     | GPIO 26 |
| SCK      | GPIO 18 |
| MOSI     | GPIO 23 |
| MISO     | GPIO 19 |
| VCC      | 3.3V |
| GND      | GND |



### 🌡️ DHT11 → ESP32

| DHT11 Pin | ESP32 |
|----------|------|
| VCC | 3.3V |
| GND | GND |
| DATA | GPIO 4 |



### 📍 GPS (NEO-6M) → ESP32

| GPS Pin | ESP32 |
|--------|------|
| TX | GPIO 16 |
| RX | GPIO 17 |
| VCC | 3.3V |
| GND | GND |



## 💡 LED Status (Transmitter)

| Condition | LED Behavior |
|----------|-------------|
| ❌ LoRa Init Failed | ⚡ Fast Blink |
| ✅ System OK | 🔵 Solid ON |
| 📤 Packet Sent | ✨ Blink Twice |

---

# 📡 Receiver Node (ESP8266 - Wemos D1 Mini)

## 📦 Components

- Wemos D1 Mini (ESP8266)  
- SX1278 LoRa Module  



## 🔗 Circuit Connections

### 📡 LoRa → ESP8266

| LoRa Pin | ESP8266 Pin |
|----------|------------|
| NSS (CS) | D8 |
| RST      | D0 |
| DIO0     | D2 |
| SCK      | D5 |
| MOSI     | D7 |
| MISO     | D6 |
| VCC      | 3.3V |
| GND      | GND |



## 💡 LED Status (Receiver)

| Priority | Condition | LED Behavior |
|---------|----------|-------------|
| 1 | ❌ LoRa Error | ⚡ Fast Blink |
| 2 | 📡 AP Mode | 🔁 Slow Blink |
| 3 | ⚠️ WiFi Lost | 🌊 Fade In/Out |
| 4 | 📶 WiFi Connected | 🔵 Solid ON |
| Event | 📥 Packet Received | ✨ Blink Twice |



## 📦 Data Format
```
T:xx.x,H:xx.x,LA:xx.x,LO:xx.x,AL:xx.x,SP:xx.x,FX:x
```



## 📶 WiFi Setup (Receiver)

1. Power ON device  
2. Connect to WiFi:
  - SSID: ```LoRa-Receiver-Setup```
  - Password: ```12345678```
3. Open browser → `http://192.168.4.1`  
4. Select WiFi network  
5. Enter password  
6. Device connects automatically  

---

## 📚 Libraries Used

- LoRa (Sandeep Mistry)  
- WiFiManager  
- ArduinoIoTCloud   
- DHT  
- TinyGPS++  

---

## ⚙️ How It Works

1. Transmitter reads sensor + GPS data  
2. Sends data via LoRa  
3. Receiver:
   - Receives packet  
   - Parses data  
   - Uploads to cloud  
4. LED indicates system status  

---
## Dashboard

[![Open in Arduino IoT Cloud](https://img.shields.io/badge/Open%20in-Arduino%20IoT%20Cloud-00979D?style=for-the-badge&logo=arduino&logoColor=white)](https://create.arduino.cc/iot)               [![Get it on Google Play](https://img.shields.io/badge/Get%20it%20on-Google%20Play-3DDC84?style=for-the-badge&logo=google-play&logoColor=white)](https://play.google.com/store/apps/details?id=cc.arduino.cloudiot)               [![Download on the App Store](https://img.shields.io/badge/Download%20on-App%20Store-000000?style=for-the-badge&logo=apple&logoColor=white)](https://apps.apple.com/app/arduino-iot-cloud/id1514254980)
---
## 👨‍💻 Author

[![Portfolio](https://img.shields.io/badge/Portfolio-Gadget%20Vishwa-ff69b4?style=for-the-badge)](https://gadgetvishwa.vercel.app/) [![GitHub](https://img.shields.io/badge/GitHub-skvhacks-181717?style=for-the-badge&logo=github)](https://github.com/skvhacks)
