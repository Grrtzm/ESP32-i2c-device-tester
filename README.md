# ESP32 I2C Device Tester

Firmware for a **TTGO T-Display ESP32** that turns the board into a small I²C device tester for first-year Applied Computer Science students.

The tester scans the I²C bus, lists detected devices on the built-in display, and can read basic values from supported sensors. It is intended as a practical lab tool to check whether I²C modules are connected correctly and still working.

> This project was fully vibe-coded. The code has been tested on real hardware where possible, but it should be treated as educational lab firmware rather than production-grade embedded software.

## Repository name

GitHub repository:

```text
https://github.com/Grrtzm/ESP32-i2c-device-tester
```

The ESP-IDF project name in `CMakeLists.txt` is currently:

```cmake
project(ESP32_ACS_I2C_Scanner)
```

This does not have to match the GitHub repository name.

## Hardware

Target board:

- TTGO T-Display ESP32
- ST7789 display
- Two side buttons:
  - **S2**: top-right button
  - **S1**: bottom-right button

Default I²C wiring:

| Signal | ESP32 pin |
|---|---:|
| SDA | GPIO21 |
| SCL | GPIO22 |
| VCC | 3.3V for most sensors |
| GND | GND |

Most supported sensors use **3.3V**. The **SPS30 particle sensor uses 5V** and consumes more current.

## Supported devices

The scanner currently contains basic support for:

- Sensirion SCD30 CO2 sensor
- Sensirion SPS30 dust / particulate matter sensor
- GY-87 MPU6050 accelerometer / gyroscope
- GY-87 QMC5883L compass
- GY-87 BMP180 temperature / pressure sensor
- VL53L1X Time-of-Flight sensor
- VL53L7CX 8x8 Time-of-Flight sensor
- AHT20 temperature / humidity sensor
- BMP280 temperature / pressure sensor
- SSD1306 OLED display

Unknown I²C devices are still shown by address.

## Test status

Tested on hardware:

- TTGO T-Display ESP32 display and buttons
- I²C scanning
- SSD1306 OLED output
- AHT20
- BMP280
- BMP180 on GY-87
- MPU6050 on GY-87
- QMC5883L compass on GY-87
- SCD30
- SPS30
- VL53L1X

Not physically tested:

- **VL53L7CX 8x8 ToF sensor**

The VL53L7CX code should work because it is based on my own working VL53L7CX library, but I did not have the sensor available during final testing.

## Usage

After flashing, the TTGO T-Display shows a boot screen, then scans the I²C bus.

Controls:

| Button | Function |
|---|---|
| S2 short press | Next device |
| S2 long press, >1 second | Read selected device |
| S1 short press | Back / reset scan |

If no I²C devices are found, the display shows the expected wiring:

```text
3.3V
GND
SDA -> GPIO21
SCL -> GPIO22
```

## Flash-only student package

The repository may include a firmware-only ZIP for students who should not receive source code.

Recommended location:

```text
firmware/ESP32_I2C_Scanner.zip
```

Recommended PDF instructions location:

```text
docs/ESP32_I2C_Scanner_usage.pdf
```

The firmware ZIP should contain at least:

```text
bootloader.bin
partition-table.bin
ESP32_ACS_I2C_Scanner.bin
```

The ESP Flash Download Tool settings are:

| File | Address |
|---|---:|
| bootloader.bin | 0x1000 |
| partition-table.bin | 0x8000 |
| ESP32_ACS_I2C_Scanner.bin | 0x10000 |

Flash settings:

| Setting | Value |
|---|---|
| ChipType | ESP32 |
| WorkMode | Develop |
| LoadMode | UART |
| Baud | 460800 |
| SPI Mode | DIO |
| SPI Speed | 40 MHz |

## Build from source

This repository contains an ESP-IDF project.

Typical build steps from an ESP-IDF command prompt:

```bat
idf.py set-target esp32
idf.py reconfigure
idf.py build
idf.py -p COMx flash monitor
```

Replace `COMx` with the COM port of your board, for example:

```bat
idf.py -p COM5 flash monitor
```

## Project structure

Suggested repository structure:

```text
ESP32-i2c-device-tester/
├── CMakeLists.txt
├── README.md
├── LICENSE
├── .gitignore
├── main/
│   ├── CMakeLists.txt
│   ├── main.c
│   ├── app_config.h
│   ├── i2c_app.c
│   ├── i2c_app.h
│   ├── ui_app.c
│   ├── ui_app.h
│   ├── device_registry.c
│   ├── device_registry.h
│   └── devices/
├── docs/
│   └── ESP32_I2C_Scanner_usage.pdf
└── firmware/
    └── ESP32_I2C_Scanner.zip
```

## Notes and limitations

- Some sensors share the same I²C address.
  - BMP180 and BMP280 may both use `0x77`.
  - VL53L1X and VL53L7CX may both use `0x29`.
- The GY-87 compass may be a QMC5883L at `0x0D`, not an HMC5883L at `0x1E`.
- The QMC5883L may only appear after enabling I²C bypass on the MPU6050.
- The SCD30 is slow; reading can take around 20 seconds.
- The SPS30 has relatively high power consumption and may affect other connected modules.
- Prefer connecting or changing sensors while the board is powered off.

## License

This project is released under the MIT License.

Third-party components, ESP-IDF components, sensor libraries, and vendor code may have their own licenses. Keep their license notices intact when redistributing.
