#include "telemetry.h"

#include <WiFi.h>
#include <WiFiUdp.h>

#include "secrets.h"

#ifndef LAMPVIEW_PORT
#define LAMPVIEW_PORT net::kDefaultViewerPort
#endif

namespace net {
namespace {

WiFiUDP gUdp;
char gIp[16] = "";

}  // namespace

#if defined(WIFI_SSID)
bool wifiConfigured() { return true; }
#else
bool wifiConfigured() { return false; }
#endif

void begin(const char* deviceId) {
  if (!wifiConfigured()) return;
#if defined(WIFI_SSID)
  char host[32];
  snprintf(host, sizeof(host), "lovelamp-%s", deviceId);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(host);
  // Modem sleep must stay on while Bluetooth is running (radio coexistence).
  WiFi.setSleep(true);
  WiFi.setAutoReconnect(true);
#if defined(WIFI_PASS)
  WiFi.begin(WIFI_SSID, WIFI_PASS);
#else
  WiFi.begin(WIFI_SSID);
#endif
  Serial.printf("# wifi: connecting to configured network as %s\n", host);
#endif
}

bool wifiUp() { return wifiConfigured() && WiFi.status() == WL_CONNECTED; }

int8_t wifiRssi() { return wifiUp() ? static_cast<int8_t>(WiFi.RSSI()) : 0; }

const char* ipString() {
  if (!wifiUp()) {
    gIp[0] = '\0';
  } else {
    const IPAddress ip = WiFi.localIP();
    snprintf(gIp, sizeof(gIp), "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
  }
  return gIp;
}

#ifndef TELEMETRY_SERIAL
#define TELEMETRY_SERIAL 1  // 0 = Wi-Fi only (for testing)
#endif

void send(const char* json, size_t len, bool toSerial) {
  if (TELEMETRY_SERIAL && toSerial) {
    Serial.write('@');
    Serial.write(reinterpret_cast<const uint8_t*>(json), len);
    Serial.write('\n');
  }

  if (!wifiUp()) return;
#if defined(LAMPVIEW_HOST)
  IPAddress target;
  target.fromString(LAMPVIEW_HOST);
#else
  const IPAddress target = WiFi.broadcastIP();
#endif
  if (gUdp.beginPacket(target, LAMPVIEW_PORT)) {
    gUdp.write(reinterpret_cast<const uint8_t*>(json), len);
    gUdp.endPacket();
  }
}

}  // namespace net
