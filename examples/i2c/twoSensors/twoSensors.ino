/**
 * @file twoSensors.ino
 * @brief Reads two GT36537 sensors on the same I2C bus.
 *
 * Every sensor ships at 0x26, so one of them needs another address first:
 *   1. Connect only the first sensor.
 *   2. Run i2c/sensorChangeAddress and send: change 2A
 *   3. Connect the second sensor, which stays at 0x26.
 *
 * Two sensors at the same address answer at once and mix their data without
 * reporting an error. This sketch does not call locate(): each object only
 * talks to its own address.
 *
 * Open the Serial monitor at 115200 baud. Send a or b to light the LED of that
 * sensor and tell the two apart.
 *
 * Compatible with ESP32, RP2040/RP2350, STM32 and AVR.
 *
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
  // AVR has fixed I2C pins; begin() ignores the pin numbers.
  #define I2C_BUS Wire
  constexpr int SDA_PIN = SDA;
  constexpr int SCL_PIN = SCL;
#else
#error "Use an ESP32, RP2040, RP2350, STM32, or AVR master"
#endif

constexpr uint32_t I2C_FREQ = 400000UL;
constexpr uint8_t SENSOR_A_ADDRESS = 0x2AU;
constexpr uint8_t SENSOR_B_ADDRESS = DevLab_GT365xx::kFactoryAddress;
constexpr uint32_t READ_INTERVAL_MS = 500U;

static_assert(SENSOR_A_ADDRESS != SENSOR_B_ADDRESS, "Each sensor needs its own address");

DevLab_GT365xx sensorA(I2C_BUS, SENSOR_A_ADDRESS, I2C_FREQ);
DevLab_GT365xx sensorB(I2C_BUS, SENSOR_B_ADDRESS, I2C_FREQ);

static void printStatus(const char *name, DevLab_GT365xx &sensor) {
  Serial.print("Sensor ");
  Serial.print(name);
  Serial.print(" at 0x");
  Serial.print(sensor.address(), HEX);
  Serial.println(sensor.isConnected() ? ": ready" : ": not found");
}

static void printReading(const char *name, DevLab_GT365xx &sensor) {
  uint16_t raw = 0U;
  Serial.print(name);
  Serial.print('=');
  if (sensor.readRaw(raw)) {
    Serial.print(raw);
  } else {
    Serial.print("--");
  }
}

static void blink(const char *name, DevLab_GT365xx &sensor) {
  Serial.print("LED ");
  Serial.print(name);
  Serial.println(sensor.ledPulse() ? ": pulse started" : ": no answer or pulse still running");
}

void setup() {
  Serial.begin(115200);
  // Wait 3 s so the Serial monitor can attach before the sensor status is printed.
  delay(3000U);

  // Each object starts the bus. The second one restarts it, because it is
  // already running.
  sensorA.beginRecovered(SDA_PIN, SCL_PIN);
  sensorB.beginRecovered(SDA_PIN, SCL_PIN, 20000U, true);
  if (!sensorA.busReady() || !sensorB.busReady()) {
    Serial.println("ERROR: I2C bus is blocked");
  }

  printStatus("A", sensorA);
  printStatus("B", sensorB);
}

void loop() {
  static uint32_t lastRead = 0U;

  while (Serial.available() > 0) {
    const char command = (char)Serial.read();
    if (command == 'a' || command == 'A') blink("A", sensorA);
    if (command == 'b' || command == 'B') blink("B", sensorB);
  }

  if (millis() - lastRead >= READ_INTERVAL_MS) {
    lastRead = millis();
    printReading("A", sensorA);
    Serial.print("  ");
    printReading("B", sensorB);
    Serial.println();
  }
}
