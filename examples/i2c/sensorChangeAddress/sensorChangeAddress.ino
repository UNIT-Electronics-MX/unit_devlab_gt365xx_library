/**
 * @file sensorChangeAddress.ino
 * @brief Changes the I2C address of a GT36537 and finds it again after the
 *        master restarts, using DevLab_GT365xx.
 *
 * The sensor keeps its own address. This sketch also remembers it in the
 * master's EEPROM. At start it tries the remembered address; if the sensor is
 * not there, it searches the bus and adopts it when exactly one GT36537 answers.
 *
 * Open the Serial monitor at 115200 baud:
 *   scan           list the devices on the bus
 *   use <hex>      talk to the sensor at that address (does not change it)
 *   change <hex>   store a new address in the sensor (08..77)
 *   reset          restore the factory address (0x26)
 *   read           read the sensor
 *   info           show the current address
 *
 * Compatible with ESP32, RP2040/RP2350, STM32 and AVR.
 *
 * @organization UNIT Electronics MX
 */

#include <Arduino.h>
#include <Wire.h>
#include <EEPROM.h>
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

// RP2040/RP2350 and ESP32 emulate the EEPROM in flash: it must be started and
// committed explicitly.
#if defined(ARDUINO_ARCH_RP2040) || defined(ARDUINO_ARCH_RP2350) || defined(ARDUINO_ARCH_ESP32)
  #define EEPROM_IS_EMULATED
#endif

constexpr uint32_t I2C_FREQ = 400000UL;
constexpr uint8_t FACTORY_ADDRESS = DevLab_GT365xx::kFactoryAddress;
constexpr int EEPROM_MARK_INDEX = 0;
constexpr int EEPROM_ADDRESS_INDEX = 1;
constexpr uint8_t EEPROM_MARK = 0xA7U;  // tells a stored address from blank memory
constexpr uint8_t MAX_SENSORS = 8U;

DevLab_GT365xx sensor(I2C_BUS, FACTORY_ADDRESS, I2C_FREQ);
String inputLine;

void printAddress(uint8_t address) {
  Serial.print("0x");
  if (address < 0x10U) Serial.print('0');
  Serial.print(address, HEX);
}

uint8_t loadAddress() {
  if (EEPROM.read(EEPROM_MARK_INDEX) != EEPROM_MARK) return FACTORY_ADDRESS;
  return EEPROM.read(EEPROM_ADDRESS_INDEX);
}

// Writes only when the value changes, to spare the memory.
void saveAddress(uint8_t address) {
  if (EEPROM.read(EEPROM_MARK_INDEX) == EEPROM_MARK &&
      EEPROM.read(EEPROM_ADDRESS_INDEX) == address) {
    return;
  }
  EEPROM.write(EEPROM_MARK_INDEX, EEPROM_MARK);
  EEPROM.write(EEPROM_ADDRESS_INDEX, address);
#if defined(EEPROM_IS_EMULATED)
  EEPROM.commit();
#endif
  Serial.print("Saved in the master: ");
  printAddress(address);
  Serial.println();
}

void showStatus() {
  Serial.print("Sensor address: ");
  printAddress(sensor.address());
  Serial.println(sensor.isConnected() ? "  (GT36537 verified)" : "  (not found)");
}

void printSensorList(const uint8_t *list, uint8_t count) {
  Serial.print("GT36537 sensors found: ");
  Serial.print(count);
  for (uint8_t i = 0U; i < count; ++i) {
    Serial.print("  ");
    printAddress(list[i]);
  }
  Serial.println();
}

void scanBus() {
  for (uint8_t address = 0x08U; address <= 0x77U; ++address) {
    if (!sensor.bus().ping(address)) continue;
    printAddress(address);
    Serial.print("  ");
    DevLabDDP::DeviceInfo info;
    Serial.println(sensor.protocol().identify(address, info)
                       ? DevLabDDP::deviceName(info.deviceId)
                       : "non-DDP");
  }
  uint8_t list[MAX_SENSORS];
  printSensorList(list, sensor.findDevices(list, MAX_SENSORS));
}

// Tries the remembered address first, then searches the bus.
void locateSensor() {
  const uint8_t saved = loadAddress();
  Serial.print("Remembered address: ");
  printAddress(saved);
  Serial.println();
  if (sensor.setAddress(saved)) return;

  uint8_t list[MAX_SENSORS];
  const uint8_t count = sensor.findDevices(list, MAX_SENSORS);
  printSensorList(list, count);
  if (count == 1U) {
    if (sensor.setAddress(list[0])) saveAddress(list[0]);
  } else if (count > 1U) {
    Serial.println("Several sensors: choose one with use <hex>");
  }
}

bool parseAddress(const String &text, uint8_t &address) {
  char *end = nullptr;
  const long value = strtol(text.c_str(), &end, 16);
  if (end == text.c_str() || *end != '\0' || value < 0x08L || value > 0x77L) {
    Serial.println("ERROR: address must be hexadecimal, 08..77");
    return false;
  }
  address = (uint8_t)value;
  return true;
}

void useAddress(const String &text) {
  uint8_t address = 0U;
  if (!parseAddress(text, address)) return;

  const uint8_t previous = sensor.address();
  if (sensor.setAddress(address)) {
    saveAddress(address);
  } else {
    Serial.println("ERROR: no GT36537 at that address");
    sensor.setAddress(previous);
  }
  showStatus();
}

void changeTo(const String &text) {
  uint8_t address = 0U;
  if (!parseAddress(text, address)) return;

  // changeAddress() refuses an address that is already in use, stores the new
  // one in the sensor and updates the object.
  if (sensor.changeAddress(address)) {
    Serial.println("OK: address changed");
    saveAddress(sensor.address());
  } else {
    Serial.println("ERROR: not changed (address in use or sensor not connected)");
  }
  showStatus();
}

void resetAddress() {
  if (sensor.resetFactoryAddress()) {
    Serial.println("OK: factory address restored");
    saveAddress(sensor.address());
  } else {
    Serial.println("ERROR: not reset (sensor not connected or factory address in use)");
  }
  showStatus();
}

void readSensor() {
  uint16_t raw = 0U;
  if (sensor.readRaw(raw)) {
    Serial.print("adc0=");
    Serial.println(raw);
  } else {
    Serial.println("ERROR: read failed");
  }
}

void printHelp() {
  Serial.println("Commands: scan | use <hex> | change <hex> | reset | read | info");
}

void processCommand(String line) {
  line.trim();
  line.toLowerCase();
  const int space = line.indexOf(' ');
  const String command = space < 0 ? line : line.substring(0, space);
  String value = space < 0 ? String() : line.substring(space + 1);
  value.trim();

  if (command == "scan") {
    scanBus();
  } else if (command == "use") {
    useAddress(value);
  } else if (command == "change") {
    changeTo(value);
  } else if (command == "reset") {
    resetAddress();
  } else if (command == "read") {
    readSensor();
  } else if (command == "info") {
    showStatus();
  } else {
    printHelp();
  }
}

void setup() {
  Serial.begin(115200);
  // Wait 3 s so the Serial monitor can attach before the sensor status is printed.
  delay(3000U);

#if defined(EEPROM_IS_EMULATED)
  EEPROM.begin(16);
#endif

  sensor.beginRecovered(SDA_PIN, SCL_PIN);
  if (!sensor.busReady()) {
    Serial.println("ERROR: I2C bus is blocked");
  }

  locateSensor();
  showStatus();
  printHelp();
}

void loop() {
  while (Serial.available() > 0) {
    const char character = (char)Serial.read();
    if (character == '\r' || character == '\n') {
      if (inputLine.length() > 0U) {
        processCommand(inputLine);
        inputLine = "";
      }
    } else if (inputLine.length() < 32U) {
      inputLine += character;
    }
  }
}
