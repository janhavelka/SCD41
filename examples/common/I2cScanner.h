/**
 * @file I2cScanner.h
 * @brief Simple I2C bus scanner for example diagnostics.
 */

#pragma once

#include <Arduino.h>
#include <Wire.h>

#include "common/Log.h"

namespace i2c {

inline void scan(uint8_t preferredAddress = 0x62, uint16_t timeoutMs = 50) {
  LOGI("Scanning I2C bus...");

  // The Wire adapter can leave a timeout as short as 1 ms. Use the scanner's
  // own bound for probes, then restore the adapter's setting.
  const uint16_t previousTimeout = Wire.getTimeOut();
  Wire.setTimeOut(timeoutMs);

  int count = 0;
  for (uint8_t address = 1; address < 127; ++address) {
    Wire.beginTransmission(address);
    const uint8_t error = Wire.endTransmission();

    if (error == 0U) {
      const char* marker = (address == preferredAddress) ? "  <target>" : "";
      LOG_SERIAL.printf("  Found device at 0x%02X%s\n", address, marker);
      count++;
    }
  }
  Wire.setTimeOut(previousTimeout);

  if (count == 0) {
    LOGW("No I2C devices found");
  } else {
    LOGI("Found %d device(s)", count);
  }
}

}  // namespace i2c
