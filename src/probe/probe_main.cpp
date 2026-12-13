// Hardware probe: a standalone firmware for learning what the Core2 + Bottom2
// stack actually has before building lamp features on it.
//
// Build/flash:  pio run -e probe -t upload   then   pio device monitor -e probe
//
// At boot it prints a hardware report. Then send one letter over serial:
//   ?  help                     r  full report again
//   i  IMU stream on/off        t  touch/button stream on/off
//   p  power stream on/off      v  vibration motor steps
//   s  speaker tones            m  microphone level (5 s)
//   l  Bottom2 LED test         d  display/rotation test
//   b  BLE scan (5 s)           w  Wi-Fi scan
//   x  stop all streams
#include <Adafruit_NeoPixel.h>
#include <M5Unified.h>
#include <NimBLEDevice.h>
#include <WiFi.h>
#include <Wire.h>
#include <esp_chip_info.h>
#include <esp_mac.h>

#include <algorithm>
#include <vector>

namespace {

// M5GO Bottom2: 10 x SK6812 on GPIO25.
constexpr int kLedPin = 25;
constexpr int kLedCount = 10;
Adafruit_NeoPixel gLeds(kLedCount, kLedPin, NEO_GRB + NEO_KHZ800);

bool gImuStream = false, gTouchStream = false, gPowerStream = false;
uint32_t gLastImuMs = 0, gLastPowerMs = 0, gLastScreenMs = 0;

const char* boardName(m5::board_t b) {
  switch (b) {
    case m5::board_t::board_M5StackCore2: return "M5Stack Core2";
    case m5::board_t::board_M5Tough: return "M5Tough";
    case m5::board_t::board_M5Stack: return "M5Stack (Basic/Gray)";
    default: return "other/unknown";
  }
}

const char* pmicName(m5::Power_Class::pmic_t p) {
  switch (p) {
    case m5::Power_Class::pmic_axp192: return "AXP192";
    case m5::Power_Class::pmic_axp2101: return "AXP2101";
    case m5::Power_Class::pmic_ip5306: return "IP5306";
    case m5::Power_Class::pmic_adc: return "ADC";
    default: return "unknown";
  }
}

const char* imuName(m5::imu_t t) {
  switch (t) {
    case m5::imu_none: return "none";
    case m5::imu_mpu6886: return "MPU6886";
    case m5::imu_bmi270: return "BMI270";
    case m5::imu_mpu6050: return "MPU6050";
    case m5::imu_mpu9250: return "MPU9250";
    case m5::imu_sh200q: return "SH200Q";
    default: return "unknown";
  }
}

void i2cScan(m5::I2C_Class& bus, const char* label) {
  Serial.printf("  %s:", label);
  if (!bus.isEnabled()) {
    Serial.println(" (not enabled)");
    return;
  }
  int found = 0;
  for (uint8_t a = 0x08; a < 0x78; ++a) {
    if (bus.start(a, false, 400000) && bus.stop()) {
      Serial.printf(" 0x%02X", a);
      ++found;
    }
  }
  Serial.printf("%s\n", found ? "" : " none");
}

void report() {
  esp_chip_info_t chip;
  esp_chip_info(&chip);
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_BT);

  Serial.println("\n===== HARDWARE REPORT =====");
  Serial.printf("Board     : %s\n", boardName(M5.getBoard()));
  Serial.printf("Chip      : ESP32 rev %d, %d cores, %lu MHz\n", chip.revision, chip.cores,
                (unsigned long)ESP.getCpuFreqMHz());
  Serial.printf("Flash     : %lu MB\n", (unsigned long)(ESP.getFlashChipSize() >> 20));
  Serial.printf("PSRAM     : %lu KB total, %lu KB free\n", (unsigned long)(ESP.getPsramSize() >> 10),
                (unsigned long)(ESP.getFreePsram() >> 10));
  Serial.printf("Heap      : %lu KB free, largest block %lu KB\n", (unsigned long)(ESP.getFreeHeap() >> 10),
                (unsigned long)(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) >> 10));
  Serial.printf("BT MAC    : %02X:%02X:%02X:%02X:%02X:%02X\n", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  Serial.printf("PMIC      : %s\n", pmicName(M5.Power.getType()));
  Serial.printf("IMU       : %s\n", imuName(M5.Imu.getType()));
  Serial.printf("Display   : %d x %d\n", M5.Display.width(), M5.Display.height());
  Serial.printf("Touch     : %s\n", M5.Touch.isEnabled() ? "yes" : "no");
  Serial.printf("Speaker   : %s   Mic: %s\n", M5.Speaker.isEnabled() ? "yes" : "no",
                M5.Mic.isEnabled() ? "yes" : "no");
  Serial.printf("RTC       : %s", M5.Rtc.isEnabled() ? "yes" : "no");
  if (M5.Rtc.isEnabled()) {
    auto dt = M5.Rtc.getDateTime();
    Serial.printf("  (%04d-%02d-%02d %02d:%02d:%02d)", dt.date.year, dt.date.month, dt.date.date, dt.time.hours,
                  dt.time.minutes, dt.time.seconds);
  }
  Serial.println();
  Serial.printf("Battery   : %d%%  %d mV  current %d mA  charging=%d\n", M5.Power.getBatteryLevel(),
                M5.Power.getBatteryVoltage(), M5.Power.getBatteryCurrent(), (int)M5.Power.isCharging());
  Serial.printf("USB VBUS  : %d mV\n", M5.Power.getVBUSVoltage());
  Serial.println("I2C scan  :");
  i2cScan(M5.In_I2C, "internal (SDA21/SCL22)");
  i2cScan(M5.Ex_I2C, "Port A   (SDA32/SCL33)");
  Serial.println("===========================");
}

void help() {
  Serial.println(
      "\nCommands: ? help | r report | i IMU stream | t touch stream | p power stream\n"
      "          v vibrate | s speaker | m mic | l LEDs | d display | b BLE scan | w WiFi scan | x stop streams");
}

void vibrateTest() {
  Serial.println("# vibration: 4 steps (level 80, 140, 200, 255), 400 ms each. Which can you feel?");
  const uint8_t levels[] = {80, 140, 200, 255};
  for (uint8_t lv : levels) {
    Serial.printf("  level %u\n", lv);
    M5.Power.setVibration(lv);
    delay(400);
    M5.Power.setVibration(0);
    delay(600);
  }
}

void speakerTest() {
  M5.Mic.end();
  M5.Speaker.begin();
  M5.Speaker.setVolume(128);
  Serial.println("# speaker: 440 Hz, 880 Hz, 1760 Hz, then a chirp at volume 128/255");
  const float freqs[] = {440, 880, 1760};
  for (float f : freqs) {
    Serial.printf("  %.0f Hz\n", f);
    M5.Speaker.tone(f, 300);
    while (M5.Speaker.isPlaying()) delay(5);
    delay(200);
  }
  for (int f = 600; f <= 2400; f += 60) {
    M5.Speaker.tone(f, 20);
    delay(18);
  }
  delay(100);
  M5.Speaker.end();
}

void micTest() {
  M5.Speaker.end();  // speaker and mic share GPIO0 on the Core2
  if (!M5.Mic.begin()) {
    Serial.println("# mic: begin() failed");
    return;
  }
  Serial.println("# mic: 5 s of levels (peak / RMS, 0..32767). Clap, talk, tap the case.");
  static int16_t buf[512];
  const uint32_t end = millis() + 5000;
  while (millis() < end) {
    if (M5.Mic.record(buf, 512, 16000)) {
      while (M5.Mic.isRecording()) delay(1);
      int32_t peak = 0;
      double sum = 0;
      for (int i = 0; i < 512; ++i) {
        peak = std::max<int32_t>(peak, abs(buf[i]));
        sum += double(buf[i]) * buf[i];
      }
      const int rms = int(sqrt(sum / 512));
      Serial.printf("  peak %5ld  rms %5d  %.*s\n", (long)peak, rms, std::min(60, rms / 50),
                    "############################################################");
    }
  }
  M5.Mic.end();
}

void ledTest() {
  Serial.println("# LEDs: all red, green, blue, white, then each index 0..9 alone.");
  Serial.println("#   Watch where each index lights up (left/right bar, which end) and say.");
  gLeds.begin();
  gLeds.setBrightness(40);
  const uint32_t cols[] = {gLeds.Color(255, 0, 0), gLeds.Color(0, 255, 0), gLeds.Color(0, 0, 255),
                           gLeds.Color(255, 255, 255)};
  const char* names[] = {"red", "green", "blue", "white"};
  for (int c = 0; c < 4; ++c) {
    Serial.printf("  all %s\n", names[c]);
    gLeds.fill(cols[c]);
    gLeds.show();
    delay(800);
  }
  for (int i = 0; i < kLedCount; ++i) {
    Serial.printf("  index %d\n", i);
    gLeds.clear();
    gLeds.setPixelColor(i, gLeds.Color(255, 120, 0));
    gLeds.show();
    delay(1200);
  }
  gLeds.clear();
  gLeds.show();
}

void displayTest() {
  auto& d = M5.Display;
  Serial.println("# display: colour fills, then rotations 0..3 with an 'UP' arrow and corner labels");
  const uint16_t cols[] = {TFT_RED, TFT_GREEN, TFT_BLUE, TFT_WHITE, TFT_BLACK};
  for (uint16_t c : cols) {
    d.fillScreen(c);
    delay(400);
  }
  for (int r = 0; r < 4; ++r) {
    d.setRotation(r);
    d.fillScreen(TFT_BLACK);
    d.setTextColor(TFT_WHITE);
    d.setTextSize(2);
    d.setTextDatum(middle_center);
    d.drawString("rotation " + String(r), d.width() / 2, d.height() / 2);
    d.fillTriangle(d.width() / 2, 10, d.width() / 2 - 20, 40, d.width() / 2 + 20, 40, TFT_YELLOW);
    d.setTextDatum(top_left);
    d.setTextSize(1);
    d.drawString("(0,0)", 2, 2);
    d.drawRect(0, 0, d.width(), d.height(), TFT_GREEN);
    Serial.printf("  rotation %d: %d x %d\n", r, d.width(), d.height());
    delay(2000);
  }
  d.setRotation(0);
  d.fillScreen(TFT_BLACK);
}

void bleScan() {
  Serial.println("# BLE: scanning 5 s (active). Strongest first.");
  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setActiveScan(true);
  scan->setInterval(100);
  scan->setWindow(99);
  NimBLEScanResults res = scan->getResults(5000, false);
  std::vector<const NimBLEAdvertisedDevice*> devs;
  for (int i = 0; i < res.getCount(); ++i) devs.push_back(res.getDevice(i));
  std::sort(devs.begin(), devs.end(), [](const NimBLEAdvertisedDevice* a, const NimBLEAdvertisedDevice* b) { return a->getRSSI() > b->getRSSI(); });
  for (auto* d : devs) {
    Serial.printf("  %4d dBm  %s  %s\n", d->getRSSI(), d->getAddress().toString().c_str(),
                  d->haveName() ? d->getName().c_str() : "");
  }
  Serial.printf("# %d devices\n", (int)devs.size());
  scan->clearResults();
}

void wifiScan() {
  Serial.println("# Wi-Fi: scanning...");
  WiFi.mode(WIFI_STA);
  int n = WiFi.scanNetworks();
  for (int i = 0; i < n; ++i) {
    Serial.printf("  %4d dBm  ch%2d  %s\n", WiFi.RSSI(i), WiFi.channel(i), WiFi.SSID(i).c_str());
  }
  Serial.printf("# %d networks\n", n);
  WiFi.scanDelete();
  WiFi.mode(WIFI_OFF);
}

void drawStatus() {
  auto& d = M5.Display;
  d.startWrite();
  d.fillRect(0, 0, d.width(), 60, TFT_NAVY);
  d.setTextColor(TFT_WHITE, TFT_NAVY);
  d.setTextSize(1);
  d.setTextDatum(top_left);
  d.setCursor(4, 4);
  d.printf("PROBE  %s  PMIC:%s  IMU:%s", boardName(M5.getBoard()), pmicName(M5.Power.getType()),
           imuName(M5.Imu.getType()));
  d.setCursor(4, 18);
  d.printf("batt %3d%%  %4d mV  %s  vbus %4d mV   ", M5.Power.getBatteryLevel(), M5.Power.getBatteryVoltage(),
           M5.Power.isCharging() ? "chg" : "   ", M5.Power.getVBUSVoltage());
  float ax, ay, az;
  M5.Imu.getAccel(&ax, &ay, &az);
  d.setCursor(4, 32);
  d.printf("acc x%+.2f y%+.2f z%+.2f g        ", ax, ay, az);
  d.setCursor(4, 46);
  d.print("touch the screen to draw; send '?' over serial");
  d.endWrite();
}

void handleCommand(char c) {
  switch (c) {
    case '?': help(); break;
    case 'r': report(); break;
    case 'i': gImuStream = !gImuStream; Serial.printf("# IMU stream %s (ax,ay,az g | gx,gy,gz dps | |a|)\n", gImuStream ? "on" : "off"); break;
    case 't': gTouchStream = !gTouchStream; Serial.printf("# touch stream %s\n", gTouchStream ? "on" : "off"); break;
    case 'p': gPowerStream = !gPowerStream; Serial.printf("# power stream %s\n", gPowerStream ? "on" : "off"); break;
    case 'v': vibrateTest(); break;
    case 's': speakerTest(); break;
    case 'm': micTest(); break;
    case 'l': ledTest(); break;
    case 'd': displayTest(); break;
    case 'b': bleScan(); break;
    case 'w': wifiScan(); break;
    case 'x': gImuStream = gTouchStream = gPowerStream = false; Serial.println("# streams off"); break;
    case '\r': case '\n': case ' ': break;
    default: Serial.printf("# unknown '%c'\n", c); help();
  }
}

}  // namespace

void setup() {
  auto cfg = M5.config();
  cfg.serial_baudrate = 115200;
  M5.begin(cfg);
  M5.Display.setRotation(0);  // native landscape on the Core2
  M5.Display.setBrightness(120);
  M5.Display.fillScreen(TFT_BLACK);

  // Bottom2 LEDs off at boot (they can latch random colours).
  gLeds.begin();
  gLeds.clear();
  gLeds.show();

  NimBLEDevice::init("lamp-probe");

  delay(300);
  report();
  help();
}

void loop() {
  M5.update();
  const uint32_t now = millis();

  while (Serial.available()) handleCommand(char(Serial.read()));

  // Touch: draw dots on screen and optionally log coordinates.
  auto t = M5.Touch.getDetail();
  if (t.isPressed() && t.y >= 60 && t.y < 240) M5.Display.fillCircle(t.x, t.y, 4, TFT_CYAN);
  if (gTouchStream && (t.wasPressed() || t.wasReleased() || t.wasClicked() || t.wasFlicked())) {
    Serial.printf("touch x=%3d y=%3d %s%s%s%s\n", t.x, t.y, t.wasPressed() ? "pressed " : "",
                  t.wasReleased() ? "released " : "", t.wasClicked() ? "clicked " : "",
                  t.wasFlicked() ? "flicked " : "");
  }
  // Core2's three red circles below the screen are touch-zone buttons.
  if (M5.BtnA.wasPressed()) Serial.println("button A");
  if (M5.BtnB.wasPressed()) Serial.println("button B");
  if (M5.BtnC.wasPressed()) {
    Serial.println("button C (clears drawing)");
    M5.Display.fillRect(0, 60, M5.Display.width(), M5.Display.height() - 60, TFT_BLACK);
  }
  if (M5.BtnPWR.wasClicked()) Serial.println("power button clicked");

  if (gImuStream && now - gLastImuMs >= 50) {
    gLastImuMs = now;
    float ax, ay, az, gx, gy, gz;
    M5.Imu.getAccel(&ax, &ay, &az);
    M5.Imu.getGyro(&gx, &gy, &gz);
    Serial.printf("%+.3f,%+.3f,%+.3f | %+7.1f,%+7.1f,%+7.1f | %.3f\n", ax, ay, az, gx, gy, gz,
                  sqrtf(ax * ax + ay * ay + az * az));
  }
  if (gPowerStream && now - gLastPowerMs >= 1000) {
    gLastPowerMs = now;
    Serial.printf("batt %d%% %d mV %d mA chg=%d vbus %d mV\n", M5.Power.getBatteryLevel(),
                  M5.Power.getBatteryVoltage(), M5.Power.getBatteryCurrent(), (int)M5.Power.isCharging(),
                  M5.Power.getVBUSVoltage());
  }
  if (now - gLastScreenMs >= 250) {
    gLastScreenMs = now;
    drawStatus();
  }
}
