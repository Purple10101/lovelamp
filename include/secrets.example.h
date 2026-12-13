#pragma once
// Copy to include/secrets.h (gitignored) and fill in real values.

// Random, unguessable ID shared by both lamps. Prefixes MQTT topics and
// (hashed) identifies the pair in Bluetooth broadcasts.
#define PAIR_ID "changeme1234"

// --- Cloud (not used yet) ---
// #define MQTT_HOST "xxxx.s1.eu.hivemq.cloud"
// #define MQTT_PORT 8883
// #define MQTT_USER_HERS "..."
// #define MQTT_PASS_HERS "..."
// #define MQTT_USER_MINE "..."
// #define MQTT_PASS_MINE "..."

// --- Wi-Fi (optional; enables wireless telemetry to tools/lampview) ---
// The ESP32 only joins 2.4 GHz networks.
// #define WIFI_SSID "your-network"
// #define WIFI_PASS "your-password"
// Telemetry is broadcast on the LAN by default. If your router drops
// broadcasts, set the laptop's IP here to send to it directly instead.
// #define LAMPVIEW_HOST "192.168.1.50"
// #define LAMPVIEW_PORT 47800
