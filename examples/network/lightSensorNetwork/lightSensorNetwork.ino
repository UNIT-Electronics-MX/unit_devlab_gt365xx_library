/**
 * @file lightSensorNetwork.ino
 * @brief Network of light sensors on one I2C bus: four GT36537, one TSL2591
 *        and one VEML7700, shown on an SSD1306 OLED and on Serial.
 *
 * Addresses used by this sketch:
 *   GT1 0x2A, GT2 0x25, GT3 0x2C, GT4 0x26  (change them in gt[] to match yours)
 *   TSL2591 0x29 (also answers at 0x28), VEML7700 0x10, SSD1306 0x3C
 *
 * Every GT36537 ships at 0x26, so each one needs its own address before they
 * share the bus: connect one at a time and use i2c/sensorChangeAddress.
 *
 * Required libraries besides DevLab_GT365xx: Adafruit SSD1306, Adafruit GFX
 * Library, Devlab_TSL2591 and DevLab_VEML7700.
 *
 * Open the Serial monitor at 115200 baud. Send 1, 2, 3 or 4 to light the LED of
 * that GT36537, or s to list the devices on the bus again.
 *
 * Compatible with ESP32, RP2040/RP2350 and STM32. An AVR board needs enough RAM
 * for the 128x64 screen buffer.
 *
 * @organization UNIT Electronics MX
 */

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Devlab_TSL2591.h>
#include <DevLab_VEML7700.h>
#include <DevLab_GT365xx.h>

#if defined(ARDUINO_ARCH_RP2040) || defined(ARDUINO_ARCH_RP2350)
constexpr int SDA_PIN = 24;
constexpr int SCL_PIN = 25;
#elif defined(ARDUINO_ARCH_ESP32)
constexpr int SDA_PIN = 6;
constexpr int SCL_PIN = 7;
#else  // STM32 and AVR use the default I2C pins of the board
constexpr int SDA_PIN = SDA;
constexpr int SCL_PIN = SCL;
#endif

// 100 kHz: with seven devices on the bus, the TSL2591 and VEML7700 fail at 400 kHz.
constexpr uint32_t I2C_FREQ = 100000UL;

constexpr uint8_t OLED_ADDRESS = 0x3CU;
constexpr uint8_t OLED_WIDTH = 128U;
constexpr uint8_t OLED_HEIGHT = 64U;  // 32 also fits: the screen uses four lines

constexpr uint32_t UPDATE_INTERVAL_MS = 500U;
constexpr uint8_t GT_COUNT = 4U;

DevLab_GT365xx gt[GT_COUNT] = {
    DevLab_GT365xx(Wire, 0x2AU, I2C_FREQ),
    DevLab_GT365xx(Wire, 0x25U, I2C_FREQ),
    DevLab_GT365xx(Wire, 0x2CU, I2C_FREQ),
    DevLab_GT365xx(Wire, 0x26U, I2C_FREQ),
};

// Keep the bus at I2C_FREQ before and after each screen update.
Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, -1, I2C_FREQ, I2C_FREQ);
Devlab_TSL2591 tsl(2591);
DevLab_VEML7700 veml;

bool oledReady = false;
bool tslReady = false;
bool vemlReady = false;

struct Readings {
  int32_t gtRaw[GT_COUNT];  // -1: no answer
  float tslLux;             // negative: not available or saturated
  float vemlLux;            // negative: not available
};

static void printBusScan() {
  Serial.print("I2C devices:");
  for (uint8_t address = 0x08U; address <= 0x77U; ++address) {
    if (!gt[0].bus().ping(address)) continue;
    Serial.print(" 0x");
    Serial.print(address, HEX);
  }
  Serial.println();
}

static void printStatus() {
  printBusScan();
  for (uint8_t i = 0U; i < GT_COUNT; ++i) {
    Serial.print("GT");
    Serial.print(i + 1U);
    Serial.print(" at 0x");
    Serial.print(gt[i].address(), HEX);
    Serial.println(gt[i].isConnected() ? ": ready" : ": not found");
  }
  Serial.println(oledReady ? "OLED: ready" : "OLED: not found");
  Serial.println(tslReady ? "TSL2591: ready" : "TSL2591: not found");
  Serial.println(vemlReady ? "VEML7700: ready" : "VEML7700: not found");
}

static Readings readAll() {
  Readings r;
  for (uint8_t i = 0U; i < GT_COUNT; ++i) {
    uint16_t raw = 0U;
    r.gtRaw[i] = gt[i].readRaw(raw) ? (int32_t)raw : -1;
  }

  r.tslLux = -1.0f;
  if (tslReady) {
    const uint32_t both = tsl.getFullLuminosity();
    r.tslLux = tsl.calculateLux((uint16_t)(both & 0xFFFFU), (uint16_t)(both >> 16));
  }

  // NOWAIT: the waiting version of readLux() blocks for days if one of its I2C
  // reads fails. The loop period is longer than the integration time anyway.
  r.vemlLux = vemlReady ? veml.readLux(VEML_LUX_NORMAL_NOWAIT) : -1.0f;
  return r;
}

static void printValue(Print &out, int32_t value) {
  if (value < 0) {
    out.print("----");
  } else {
    out.print(value);
  }
}

static void printLux(Print &out, float lux) {
  if (lux < 0.0f) {
    out.print("----");
  } else {
    out.print(lux, 1);
  }
}

static void showOnSerial(const Readings &r) {
  for (uint8_t i = 0U; i < GT_COUNT; ++i) {
    Serial.print("GT");
    Serial.print(i + 1U);
    Serial.print('=');
    printValue(Serial, r.gtRaw[i]);
    Serial.print("  ");
  }
  Serial.print("TSL=");
  printLux(Serial, r.tslLux);
  Serial.print(" lx  VEML=");
  printLux(Serial, r.vemlLux);
  Serial.println(" lx");
}

static void showOnDisplay(const Readings &r) {
  if (!oledReady) return;

  display.clearDisplay();
  display.setCursor(0, 0);
  for (uint8_t i = 0U; i < GT_COUNT; ++i) {
    display.setCursor((i % 2U) * 64, (i / 2U) * 8);
    display.print("GT");
    display.print(i + 1U);
    display.print(' ');
    printValue(display, r.gtRaw[i]);
  }
  display.setCursor(0, 16);
  display.print("TSL  ");
  printLux(display, r.tslLux);
  display.print(" lx");
  display.setCursor(0, 24);
  display.print("VEML ");
  printLux(display, r.vemlLux);
  display.print(" lx");
  display.display();
}

void setup() {
  Serial.begin(115200);
  // Wait 3 s so the Serial monitor can attach before the status is printed.
  delay(3000U);

  // The first object recovers and starts the bus; the others restart it.
  for (uint8_t i = 0U; i < GT_COUNT; ++i) {
    gt[i].beginRecovered(SDA_PIN, SCL_PIN, 20000U, i != 0U);
  }
  if (!gt[0].busReady()) {
    Serial.println("ERROR: I2C bus is blocked");
  }

  // display.begin() does not detect the screen, so check the address first.
  // periphBegin = false: the bus is already running.
  oledReady = gt[0].bus().ping(OLED_ADDRESS) &&
              display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS, true, false);
  if (oledReady) {
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
  }

  tslReady = tsl.begin(&Wire);
  if (tslReady) {
    tsl.setGain(TSL2591_GAIN_MED);
    tsl.setTiming(TSL2591_INTEGRATIONTIME_100MS);
  }

  vemlReady = veml.begin(&Wire);

  Wire.setClock(I2C_FREQ);
  printStatus();
}

void loop() {
  static uint32_t lastUpdate = 0U;

  while (Serial.available() > 0) {
    const char command = (char)Serial.read();
    if (command >= '1' && command < '1' + GT_COUNT) {
      gt[command - '1'].ledPulse();
    } else if (command == 's') {
      printStatus();
    }
  }

  if (millis() - lastUpdate >= UPDATE_INTERVAL_MS) {
    lastUpdate = millis();
    const Readings r = readAll();
    showOnSerial(r);
    showOnDisplay(r);
  }
}
