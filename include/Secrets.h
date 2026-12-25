#pragma once

// File nay da duoc them vao .gitignore de tranh lo mat khau len GitHub.
#define WIFI_SSID       "Phu103"
#define WIFI_PASSWORD   "14159265"

// IP LAN Wi-Fi cua may chay Node-RED + Mosquitto (cung mang Wi-Fi voi ESP32).
// Luu y: 192.168.84.1 truoc day la VMware VMnet8 (ESP32 khong ket noi duoc).
// Neu router doi IP may tinh, chay 'ipconfig' -> xem Wireless LAN adapter Wi-Fi -> IPv4 Address.
#define MQTT_HOST       "192.168.1.18"
#define MQTT_PORT       1883
