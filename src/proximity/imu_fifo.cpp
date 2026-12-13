#include "imu_fifo.h"

#include <Arduino.h>
#include <M5Unified.h>

namespace imufifo {
namespace {

constexpr uint8_t kAddr = 0x68;
constexpr uint32_t kFreq = 400000;

// BMI270 registers (datasheet section 5).
constexpr uint8_t kFifoLength0 = 0x24;  // byte count, 14 bits over 0x24..0x25
constexpr uint8_t kFifoData = 0x26;
constexpr uint8_t kAccConf = 0x40;
constexpr uint8_t kFifoDowns = 0x45;
constexpr uint8_t kFifoConfig0 = 0x48;
constexpr uint8_t kFifoConfig1 = 0x49;
constexpr uint8_t kCmd = 0x7E;

// ACC_CONF: bit 7 performance mode, bits 6..4 filter (2 = normal), bits 3..0
// output rate (0xA = 400 Hz).
constexpr uint8_t kAccConf400 = 0xAA;
// FIFO_DOWNS: filtered accel (bit 7) and gyro (bit 3) data, no downsampling.
constexpr uint8_t kDownsFiltered = 0x88;
// FIFO_CONFIG_0: keep the newest data when full (bit 0 = 0), no sensor-time frame.
constexpr uint8_t kConfig0 = 0x00;
// FIFO_CONFIG_1: accel only (bit 6), headerless: every frame is 6 bytes, x/y/z.
constexpr uint8_t kConfig1AccOnly = 0x40;
constexpr uint8_t kCmdFifoFlush = 0xB0;

constexpr int kFrameBytes = 6;
constexpr float kCountsPerG = 4096.0f;  // +-8 g range
constexpr int kChunkFrames = 40;        // 240 bytes per I2C read

bool gOk = false;

}  // namespace

bool begin() {
  gOk = false;
  if (M5.Imu.getType() != m5::imu_t::imu_bmi270) return false;
  auto& i2c = M5.In_I2C;
  i2c.writeRegister8(kAddr, kAccConf, kAccConf400, kFreq);
  i2c.writeRegister8(kAddr, kFifoDowns, kDownsFiltered, kFreq);
  i2c.writeRegister8(kAddr, kFifoConfig0, kConfig0, kFreq);
  i2c.writeRegister8(kAddr, kFifoConfig1, kConfig1AccOnly, kFreq);
  delay(2);
  i2c.writeRegister8(kAddr, kCmd, kCmdFifoFlush, kFreq);
  delay(2);
  const uint8_t conf = i2c.readRegister8(kAddr, kAccConf, kFreq);
  const uint8_t c1 = i2c.readRegister8(kAddr, kFifoConfig1, kFreq);
  gOk = conf == kAccConf400 && c1 == kConfig1AccOnly;
  Serial.printf("# imu fifo %s: ACC_CONF=0x%02X FIFO_CONFIG_1=0x%02X\n", gOk ? "on" : "FAILED", conf, c1);
  return gOk;
}

int available() {
  if (!gOk) return 0;
  uint8_t b[2];
  if (!M5.In_I2C.readRegister(kAddr, kFifoLength0, b, 2, kFreq)) return 0;
  const int bytes = b[0] | ((b[1] & 0x3F) << 8);
  return bytes / kFrameBytes;
}

int read(float (*out)[3], int maxSamples) {
  if (!gOk) return 0;
  int done = 0;
  uint8_t buf[kChunkFrames * kFrameBytes];
  while (done < maxSamples) {
    int n = maxSamples - done;
    if (n > kChunkFrames) n = kChunkFrames;
    if (!M5.In_I2C.readRegister(kAddr, kFifoData, buf, n * kFrameBytes, kFreq)) break;
    for (int i = 0; i < n; ++i) {
      const uint8_t* f = buf + i * kFrameBytes;
      for (int a = 0; a < 3; ++a) {
        const int16_t v = static_cast<int16_t>(f[2 * a] | (f[2 * a + 1] << 8));
        out[done + i][a] = v / kCountsPerG;
      }
    }
    done += n;
  }
  return done;
}

}  // namespace imufifo
