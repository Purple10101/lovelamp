#pragma once
// Telemetry for the host viewer (tools/lampview). Every message is one JSON
// object. It is printed over USB serial as a line starting with '@', and, when
// Wi-Fi credentials are set in secrets.h, also sent as a UDP datagram to the
// LAN broadcast address (or to LAMPVIEW_HOST if that is defined).
//
// Wi-Fi is optional: without WIFI_SSID the lamp behaves exactly as before and
// telemetry goes over USB only.
#include <Arduino.h>

namespace net {

constexpr uint16_t kDefaultViewerPort = 47800;

// Prepares serial output and, if configured, starts connecting to Wi-Fi
// (non-blocking; reconnects automatically).
void begin(const char* deviceId);

// Sends one JSON message (no trailing newline) over UDP if Wi-Fi is up, and
// over serial unless toSerial is false.
void send(const char* json, size_t len, bool toSerial = true);

bool wifiConfigured();
bool wifiUp();
int8_t wifiRssi();       // dBm, 0 when not connected
const char* ipString();  // "" when not connected

}  // namespace net
