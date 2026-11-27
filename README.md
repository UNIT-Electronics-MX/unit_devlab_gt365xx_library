# DevLab_GT365xx

Arduino library for the GT36537 light sensor (LDR) using the DevLab Device
Protocol (DDP) over I2C.

The sensor node is a PY32F003 that reads the midpoint of an LDR voltage
divider on PA2 (`ADC_IN2`) and exposes the 12-bit result through I2C. This
library gives Arduino sketches the DDP master needed to discover, validate and
read it.

Compatible with ESP32, RP2040/RP2350 and Arduino-compatible platforms.

---

# Features

- DDP 1.0 master through the `DevLabDDP` dependency
- Device identification (Device ID `0x0106`) before any read or write
- 12-bit light reading (`0` to `4095`), updated by the firmware every 20 ms
- Raw and inverted readings, each as a raw count or a `0-100%` percentage
- I2C address reassignment (`0x08` to `0x77`) and factory address restore (`changeAddress`, `resetFactoryAddress`)
- Sensor search when its address is unknown (`locate`, `findDevices`)
- Several sensors on the same bus, each with its own address
- Averaging window selection and read-back (`setAveraging`, `readAveraging`: 1, 4, 8, 16 or 24 samples)
- Built-in indicator LED control (`ledOn`, `ledOff`, `ledPulse`)
- Indicator pulse time (`setPulseTime`, `readPulseTime`: 25 to 1000 ms in 25 ms steps)
- Bus recovery (`beginRecovered`) for a slave left mid-transaction
- Ready-to-use examples for Serial output, the serial plotter, the indicator LED, and address management
- Supports custom I2C pins

---

# Supported Interfaces

| Interface | Support Status |
|---|---|
| I2C | Supported |
| SPI | Not available |

---

# Installation

## Manual Installation

1. Open Arduino IDE
2. Go to:

```text
Sketch -> Library Manager -> Search DevLab_GT365xx...
```

3. Click on Install (the `DevLabDDP` dependency is installed with it)

4. Compile and upload the examples for the sensor

---

# Quick Start Example

```cpp
#include <Arduino.h>
#include <Wire.h>
#include <DevLab_GT365xx.h>

#define SDA_PIN 6
#define SCL_PIN 7

DevLab_GT365xx sensor(Wire);   // factory address 0x26

void setup() {
  Serial.begin(115200);

  sensor.beginRecovered(SDA_PIN, SCL_PIN);
  // Also finds a single sensor whose address was changed.
  if (!sensor.locate()) {
    Serial.println("GT36537 initialization failed.");
    while (1);
  }
}

void loop() {
  uint16_t raw;

  if (sensor.readRaw(raw)) {
    Serial.print("ADC0: ");
    Serial.print(raw);

    Serial.print(" (");
    Serial.print((raw * 100.0f) / 4095.0f);
    Serial.println(" %)");
  }

  delay(250);
}
```

`DevLab_GT365xx` owns its own `DevLab_I2C_Orchestrator` internally, so construct it from a `TwoWire` bus (as above) rather than wiring up the orchestrator by hand — passing a bus straight into `DevLabDDP::Master` does not compile, since that constructor takes the orchestrator by non-const reference.

---

# Indicator LED

The GT36537 node has a built-in indicator LED that can be driven over I2C.

| Function | Description |
|---|---|
| `ledOn()` | Turns the LED on and leaves it on. |
| `ledOff()` | Turns the LED off. |
| `ledPulse()` | Lights the LED for the stored pulse time, then turns it off by itself. Returns `false` while a previous pulse is still running. |
| `setPulseTime(ms)` | Sets the pulse duration, 25 to 1000 ms in 25 ms steps. It is stored in the device and kept after a power cycle. |
| `readPulseTime(ms)` | Reads the stored pulse duration. |

Each function returns `true` only when the device acknowledges the command.
The device does not report whether the LED is lit, so there is no state
read-back.

```cpp
sensor.setPulseTime(200);   // 200 ms pulses
sensor.ledPulse();          // blink once
sensor.ledOn();             // stay on
sensor.ledOff();
```

---

# I2C Address

Every sensor ships at `0x26` (`DevLab_GT365xx::kFactoryAddress`), which is also
the default address of the class. A new address is stored inside the sensor and
is kept after a power cycle.

| Function | Description |
|---|---|
| `address()` | Returns the address the object talks to. |
| `setAddress(addr)` | Makes the object talk to `addr` (`0x08` to `0x77`). The sensor is not modified. Returns `true` when a GT36537 is verified there; the object keeps `addr` even when it returns `false`. |
| `locate()` | Connects to the sensor even if its address was changed. |
| `changeAddress(addr)` | Stores a new address in the sensor and updates the object. |
| `resetFactoryAddress()` | Restores `0x26` in the sensor and updates the object. |
| `findDevices(list, maxCount)` | Writes the addresses of the GT36537 sensors on the bus into `list` and returns how many were written. |

The bus must be started (`begin` or `beginRecovered`) before using them.

## locate()

1. Tries the current address of the object. If the sensor is there, it returns
   `true` without searching.
2. Otherwise it searches the bus. If exactly one GT36537 answers, the object
   adopts its address and returns `true`.
3. With no sensor, or more than one, it returns `false` and the address of the
   object does not change.

```cpp
sensor.beginRecovered(SDA_PIN, SCL_PIN);
if (sensor.locate()) {
  Serial.println(sensor.address(), HEX);
}
```

The search sends a DDP identification query to every device that answers on the
bus.

## changeAddress()

Returns `false`, leaving the sensor unchanged, when the address is out of range,
the sensor is not connected, or another connected device already answers at the
new address.

```cpp
if (sensor.changeAddress(0x2A)) {
  // The sensor and the object now use 0x2A.
}
```

## resetFactoryAddress()

Sends the DDP factory reset command, restarts the sensor and verifies it at
`0x26`. Only the address is restored: the averaging window and the pulse time are
kept. The call blocks for about 0.4 s. It returns `false` when the sensor is not
connected or another device already uses `0x26`.

```cpp
if (sensor.resetFactoryAddress()) {
  // The sensor is back at 0x26.
}
```

## Several sensors on one bus

Each sensor needs its own address. Two sensors at the same address answer at the
same time and mix their data, and no error is reported.

1. Connect only the first sensor and change its address, for example to `0x2A`.
2. Connect the second sensor, which stays at `0x26`.
3. Create one object per address and do not call `locate()`.

```cpp
DevLab_GT365xx sensorA(Wire, 0x2A);
DevLab_GT365xx sensorB(Wire, 0x26);

void setup() {
  sensorA.beginRecovered(SDA_PIN, SCL_PIN);
  // The bus is already running: restart it.
  sensorB.beginRecovered(SDA_PIN, SCL_PIN, 20000, true);
}
```

---

# Examples

| Example | Baud | What it does |
|---|---:|---|
| `light/serialLightRead` | 9600 | Prints the reading and its percentage. |
| `light/serialLightReadInverted` | 9600 | Prints the inverted reading and its percentage. |
| `light/serialLightRawPlot` | 115200 | Prints one raw count per line for a plotter. |
| `light/serialLightAveraging` | 115200 | Selects the averaging window and prints the reading. |
| `light/serialLightAveragingInverted` | 115200 | Same, with the inverted reading. |
| `led/userLed` | 115200 | Controls the indicator LED and its pulse time. |
| `i2c/sensorChangeAddress` | 115200 | Changes, restores and searches the sensor address, and remembers it in the master. |
| `i2c/twoSensors` | 115200 | Reads two sensors on the same bus. |
| `network/lightSensorNetwork` | 115200 | Four GT36537, a TSL2591 and a VEML7700 on one bus, shown on an SSD1306 OLED. |
| `i2c/changeAddress` | 115200 | Scans the bus and changes the address using `DevLabDDP` directly. |
| `i2c/i2c_scanner` | 115200 | Lists the addresses that answer on the bus. |

The `light` and `led` examples call `locate()`, so they work with one sensor at
any address.

---

# Wiring Example

| GT36537 node | MCU |
|---|---|
| SDA | SDA (GPIO6 on ESP32, GPIO24 on RP2040/RP2350 Wire) |
| SCL | SCL (GPIO7 on ESP32, GPIO25 on RP2040/RP2350 Wire) |
| VCC | 3.3V |
| GND | GND |

---

# Compatibility

| MCU Platform | Status |
|---|---|
| ESP32 | Compatible |
| ESP32-S3 | Compatible |
| RP2040 / RP2350 | Compatible |
| AVR (Uno, Nano, Mega, Leonardo) | Compatible (fixed I2C pins per board variant) |

---

# Notes

The reading is a relative light measurement, not lux. The GT36537 is an LDR
(20 to 30 kOhm at 10 lux, up to 2 MOhm in darkness, typical response 20 ms
rising and 30 ms falling). Converting counts to lux needs the fixed resistor,
the reference voltage, the optical geometry and a calibration against a lux
meter.

The direction of the reading depends on which end of the divider carries the
LDR. Cover and uncover the sensor before defining thresholds, and use two
thresholds (on/off) to add hysteresis and avoid noise near the limit.

The firmware answers two equivalent read commands, both returning the same
little-endian `uint16`:

| Command | Name |
|---:|---|
| `0x60` | `CMD_READ_ADC0` |
| `0x80` | `CMD_GT36537_RAW` |

The factory I2C address is `0x26` and can be changed with the
`i2c/sensorChangeAddress` example.

---

# Folder Structure

```text
DevLab_GT365xx/
├── examples/
│   ├── i2c/
│   │   ├── changeAddress/
│   │   ├── i2c_scanner/
│   │   ├── sensorChangeAddress/
│   │   └── twoSensors/
│   ├── network/
│   │   └── lightSensorNetwork/
│   ├── led/
│   │   └── userLed/
│   └── light/
│       ├── serialLightRead/
│       ├── serialLightReadInverted/
│       ├── serialLightAveraging/
│       ├── serialLightAveragingInverted/
│       └── serialLightRawPlot/
├── src/
│   ├── DevLab_GT365xx.h
│   └── DevLab_GT365xx.cpp
├── library.properties
├── README.md
└── LICENSE
```

---

# Version

| Parameter | Value |
|---|---|
| Library Name | DevLab_GT365xx |
| Version | 1.1.0 |
| Communication | I2C (DDP 1.0) |
| Device ID | `0x0106` |
| Architecture | Cross-platform |

---

# Author

UNIT Electronics - DevLab Ecosystem

---

# License

MIT License
