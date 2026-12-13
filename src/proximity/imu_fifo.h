#pragma once
// Reads the Core2's BMI270 accelerometer through its FIFO (2026-12-13).
//
// M5Unified leaves the BMI270 at its defaults: 100 Hz with a ~40 Hz filter and
// no FIFO, so only the latest sample can be read. The status screen blocks the
// loop for ~56 ms of every 100 ms, so most knocks were never seen (IDEAS.md,
// hardware findings). Here the accelerometer runs at 400 Hz (performance mode,
// normal filter, ~160 Hz bandwidth) and every sample goes into the chip's FIFO,
// which the loop drains in bulk: samples taken during a screen draw are kept.
//
// Samples come out in g, in M5Unified's frame for the Core2 (which applies no
// axis remapping to the BMI270, at +-8 g = 4096 counts per g), so they match
// M5.Imu.getAccel() and the orientation notes in bump.h.
//
// Only the accelerometer goes into the FIFO; M5.Imu.getGyro() still works, by
// reading the data registers directly.
#include <stdint.h>

namespace imufifo {

constexpr float kOdrHz = 400.0f;

// Sets up the BMI270 (I2C 0x68) and empties its FIFO. Returns false if the IMU
// isn't a BMI270 or the settings didn't stick; the caller then falls back to
// M5.Imu.update().
bool begin();

// Whole samples waiting in the FIFO (it holds up to ~1000, 2.5 s at 400 Hz).
int available();

// Reads up to maxSamples of the oldest samples, in order, into out (g).
// Returns how many were read.
int read(float (*out)[3], int maxSamples);

}  // namespace imufifo
