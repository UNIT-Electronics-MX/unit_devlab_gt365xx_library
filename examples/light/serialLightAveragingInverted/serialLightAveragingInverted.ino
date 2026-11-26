/**
 * @file serialLightAveragingInverted.ino
 * @brief Selects the GT36537 averaging window and prints the inverted ADC
 *        reading and relative percentage over Serial.
 *
 * The GT36537 samples its LDR every 20 ms and returns a moving average of the
 * last N samples (N = 1, 4, 8, 16 or 24). A larger window gives a steadier
 * reading but takes N x 20 ms to follow a complete change in light.
 *
 * When the raw value falls as light increases, readInvertRaw() flips the scale
 * (inverted = 4095 - raw) so the reported value rises with more light instead.
 *
 * The window is stored in the device and kept after a power cycle, so this
 * sketch only writes it when it differs from the stored value, and again when
 * you type a new one. Open Serial at 115200 baud and enter 1, 4, 8, 16 or 24.
 *
 * The value is a relative light measurement (0-4095), not lux.
 *
 * @author Jonathan Mejorado
 * @organization UNIT Electronics MX
 */

#include <Arduino.h>
#include <Wire.h>
#include <DevLab_GT365xx.h>

#if defined(ARDUINO_ARCH_RP2040) || defined(ARDUINO_ARCH_RP2350)
  #define I2C_BUS Wire
  constexpr int SDA_PIN = 24;
  constexpr int SCL_PIN = 25;
#elif defined(ARDUINO_ARCH_ESP32)
  #define I2C_BUS Wire
  constexpr int SDA_PIN = 6;
  constexpr int SCL_PIN = 7;
#elif defined(ARDUINO_ARCH_STM32)
  // STM32duino: default I2C pins of the selected board.
  #define I2C_BUS Wire
  constexpr int SDA_PIN = SDA;
  constexpr int SCL_PIN = SCL;
#elif defined(ARDUINO_ARCH_AVR)
  // AVR has fixed I2C pins (Uno/Nano: A4/A5, Mega: 20/21, Leonardo: 2/3);
  // SDA/SCL come from the board variant and begin() ignores the pin numbers.
  #define I2C_BUS Wire
  constexpr int SDA_PIN = SDA;
  constexpr int SCL_PIN = SCL;
#else
#error "Use an ESP32, RP2040, RP2350, STM32, or AVR master"
#endif

constexpr uint32_t I2C_FREQ = 400000UL;
constexpr uint8_t SENSOR_ADDRESS = DevLab_GT365xx::kFactoryAddress;
constexpr uint32_t READ_INTERVAL_MS = 250U;
constexpr uint8_t DEFAULT_AVERAGING = 8U;   // Applied at startup if different.

DevLab_GT365xx sensor(I2C_BUS, SENSOR_ADDRESS, I2C_FREQ);

void printAveraging() {
  uint8_t samples = 0U;
  if (sensor.readAveraging(samples)) {
    Serial.print("Averaging window: ");
    Serial.print(samples);
    Serial.print(" samples (");
    Serial.print(samples * 20U);
    Serial.println(" ms for a completely new average)");
  } else {
    Serial.println("ERROR: could not read the averaging window");
  }
}

// Writes the window only when it differs, to avoid needless Flash writes.
void applyAveraging(uint8_t samples) {
  uint8_t current = 0U;
  if (sensor.readAveraging(current) && current == samples) {
    Serial.println("Averaging window already set");
    return;
  }
  // Blocks for samples x 20 ms so the next reading is already a full average.
  if (!sensor.setAveraging(samples)) {
    Serial.println("ERROR: use 1, 4, 8, 16 or 24 samples");
    return;
  }
  printAveraging();
}

void setup() {
  Serial.begin(115200);
  // Wait 3 s so the Serial monitor can attach before the sensor status is printed.
  delay(3000U);
  Serial.setTimeout(50);   // Keeps parseInt() from stalling the readings.

  sensor.beginRecovered(SDA_PIN, SCL_PIN);
  if (!sensor.busReady()) {
    Serial.println("ERROR: I2C bus is blocked");
    return;
  }

  // Also finds a single sensor whose address was changed.
  if (!sensor.locate()) {
    Serial.println("ERROR: no GT36537 found, or several (set SENSOR_ADDRESS)");
    return;
  }

  sensor.printInfo();
  applyAveraging(DEFAULT_AVERAGING);
  Serial.println("Enter 1, 4, 8, 16 or 24 to change the averaging window");
}

void loop() {
  if (!sensor.isConnected()) {
    return;
  }

  if (Serial.available() > 0) {
    const long requested = Serial.parseInt();
    while (Serial.available() > 0) Serial.read();   // Discard the line ending.
    if (requested > 0L) {
      applyAveraging((uint8_t)requested);
    }
  }

  static uint32_t lastRead = 0U;
  if (millis() - lastRead < READ_INTERVAL_MS) {
    return;
  }
  lastRead = millis();

  uint16_t inverted = 0U;
  if (sensor.readInvertRaw(inverted)) {
    float percent = (inverted * 100.0f) / 4095.0f;
#if defined(ARDUINO_ARCH_AVR) || defined(ARDUINO_ARCH_STM32)
    // AVR Serial has no printf(), and newlib-nano/avr-libc printf lack %f.
    Serial.print("adc0_inverted=");
    Serial.print(inverted);
    Serial.print(" percent=");
    Serial.println(percent, 1);
#else
    Serial.printf("adc0_inverted=%u percent=%.1f\n", inverted, percent);
#endif
  } else {
    Serial.println("ERROR: light read failed");
  }
}
