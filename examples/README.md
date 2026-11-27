# GT36537 DDP examples

| Example | Purpose |
|---|---|
| `light/serialLightRead` | Verify Device ID `0x0106` and print `adc0=<counts>` plus the relative percentage through Serial. |
| `light/serialLightReadInverted` | Print the inverted reading (`4095 - raw`) and its percentage. |
| `light/serialLightRawPlot` | Print only one ADC count per line for `python/serial_plotter.py` or the Arduino Serial Plotter. |
| `light/serialLightAveraging` | Select the averaging window (1, 4, 8, 16 or 24 samples) from Serial and print the reading. The window is stored in the device and kept after a power cycle. |
| `light/serialLightAveragingInverted` | Same as `serialLightAveraging`, but prints the inverted reading (`4095 - raw`) so the value rises with more light. |
| `led/userLed` | Turn the built-in indicator LED on and off, fire a timed pulse and set the pulse time from Serial. |
| `i2c/sensorChangeAddress` | Change, restore and search the sensor address with `DevLab_GT365xx`. |
| `i2c/twoSensors` | Read two sensors on the same bus. |
| `network/lightSensorNetwork` | Network of light sensors with an OLED. |
| `i2c/changeAddress` | Interactively change the address of a GT36537 DDP node with `DevLabDDP`. |
| `i2c/i2c_scanner` | List the addresses that answer on the bus. |

`serialLightRead` and `serialLightReadInverted` use 9600 baud; the others use
115200 baud.

The `light` and `led` examples call `locate()`: they try `0x26` and, if the
sensor is not there, search the bus and use it when exactly one GT36537 answers.

The value is a 12-bit ADC count (`0` to `4095`) of the LDR divider on PA2, not
lux. Its direction depends on which end of the divider carries the LDR: cover
and uncover the sensor to check it before defining thresholds.

`serialLightRawPlot` uses 115200 baud and produces output such as `2652`, with
no headers or extra fields during acquisition.

## sensorChangeAddress

Open Serial at 115200 baud and enter:

| Command | Action |
|---|---|
| `scan` | List the devices on the bus. |
| `use <hex>` | Talk to the sensor at that address, without changing it. |
| `change <hex>` | Store a new address in the sensor (`08` to `77`). |
| `reset` | Restore the factory address `0x26`. |
| `read` | Read the sensor. |
| `info` | Show the current address. |

The sketch saves the address in the EEPROM of the master. At start it tries that
address and, if the sensor is not there, searches the bus.

## twoSensors

1. Connect only the first sensor, run `sensorChangeAddress` and send `change 2A`.
2. Connect the second sensor, which stays at `0x26`.
3. Run `twoSensors`. It prints both readings every 500 ms. Send `a` or `b` to
   light the LED of that sensor.

## lightSensorNetwork

| Device | Address |
|---|---|
| GT36537 (GT1 to GT4) | `0x2A`, `0x25`, `0x2C`, `0x26` |
| TSL2591 | `0x29` (also answers at `0x28`) |
| VEML7700 | `0x10` |
| SSD1306 OLED | `0x3C` |

Requires the Adafruit SSD1306, Adafruit GFX Library, Devlab_TSL2591 and
DevLab_VEML7700 libraries. Give each GT36537 its address before connecting them
together, or change the addresses in `gt[]` to match yours.

The screen and Serial show the four readings and both lux values every 500 ms.
Send `1` to `4` to light the LED of a GT36537, or `s` to list the bus.

The bus runs at 100 kHz. With all seven devices connected, 400 kHz was not
reliable for the TSL2591 and VEML7700.

## changeAddress

The sketch verifies Device ID `0x0106` before modifying anything. It scans the
bus at startup and again after a successful change. Open Serial at 115200 baud
and enter, for example:

```text
scan
change 26 2A
```

## Wiring and address

ESP32 uses SDA GPIO6 and SCL GPIO7. RP2040/RP2350 uses `Wire` (I2C0), SDA GPIO24
and SCL GPIO25. The factory I2C address is `0x26`.
