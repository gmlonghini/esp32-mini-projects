# ESP32 Wi-Fi Humidifier

<p align="center">
  <img src="docs/gif-project.gif" alt="ESP32 Wi-Fi humidifier project demo" width="270">
</p>

An ESP-IDF project that turns a small humidifier into a locally controlled
smart device using an ESP32, an AHT10 temperature and humidity sensor, an OLED
display, and a relay module.

The ESP32 creates its own Wi-Fi access point and serves a responsive web
dashboard. The humidifier can be controlled manually, operated in timed
cycles, or controlled automatically from a target relative-humidity value.
The project works locally and does not require an internet connection.

## Features

- Local Wi-Fi access point and embedded HTTP server;
- Web dashboard with live temperature, humidity, relay, and mode status;
- Manual, timed, and automatic operating modes;
- Automatic control based on a configurable humidity target;
- Minimum relay-change interval to avoid rapid on/off cycling;
- Configuration saved in ESP32 NVS and restored after reboot;
- OLED display with the current AHT10 readings;
- Hardware diagrams and assembly photos in [`docs/`](docs/README.md).

## Hardware

- ESP32 development board;
- AHT10 temperature and humidity sensor;
- 128×64 I²C OLED display, SSD1306-compatible;
- Relay module compatible with the ESP32 control signal;
- 5 V humidifier;
- 5 V power supply for the relay and humidifier;
- Breadboard and jumper wires.

### Wiring

| Signal / component | ESP32 or power connection |
| --- | --- |
| OLED VCC | 3.3 V |
| OLED GND | GND |
| OLED SDA | GPIO32 / SDA |
| OLED SCL | GPIO33 / SCL |
| AHT10 VCC | 3.3 V |
| AHT10 GND | GND |
| AHT10 SDA | GPIO32 / SDA |
| AHT10 SCL | GPIO33 / SCL |
| Relay VCC | 5 V |
| Relay GND | Common GND |
| Relay IN | GPIO26 |
| Relay COM | 5 V supply positive |
| Relay NO | Humidifier positive input |
| Humidifier negative input | 5 V supply GND |

#### Wiring schematic

<p align="center">
  <img src="docs/esp32-humidifier-schematic.png" alt="ESP32 humidifier wiring schematic" width="78%">
</p>

#### Hardware assembly

<p align="center">
  <img src="docs/humidifier-hardware.webp" alt="ESP32 humidifier hardware assembly" width="42%">
</p>

> Confirm the pinout of your relay module and the current requirements of your
> humidifier before powering the circuit. The ESP32 GPIO must only drive the
> relay input; it must not power the humidifier directly.

## How it works

At startup, the firmware initializes the saved configuration, I²C devices,
the relay output, the Wi-Fi access point, and the web server. The AHT10 is read
every two seconds and the values are shown on the OLED and in the dashboard.

<p align="center">
  <img src="docs/humidifier-architecture-diagram.png" alt="ESP32 humidifier system architecture" width="78%">
</p>

The control modes are:

- **Manual:** the relay follows the on/off command from the dashboard;
- **Timed:** the relay alternates between configurable on and off periods;
- **Automatic:** the relay turns on below the target humidity and turns off
  when the target is reached. A configurable minimum interval protects the
  relay and humidifier from rapid cycling.

## Web dashboard

<p align="center">
  <img src="docs/humidifier-dashboard.webp" alt="ESP32 humidifier web dashboard" width="38%">
</p>

1. Build and flash the firmware.
2. Connect a phone or computer to the Wi-Fi network created by the ESP32:
   - SSID: `Umidificador-ESP32`
   - Password: `umidificador`
3. Open `http://192.168.4.1` in a browser.
4. Select a mode, configure its parameters, and click **Save configuration**.

The access point is local to the ESP32. No cloud service or internet access is
needed.

## Build and flash

The project requires a configured [ESP-IDF](https://docs.espressif.com/projects/esp-idf/)
environment.

```bash
idf.py set-target esp32
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

Replace `/dev/ttyUSB0` with the serial port used by your board.

## Project structure

```text
.
├── CMakeLists.txt
├── main
│   ├── CMakeLists.txt
│   ├── main.c              # Initialization, Wi-Fi AP, and sensor loop
│   ├── aht10.c/.h          # AHT10 driver
│   ├── display.c/.h        # SSD1306-compatible OLED driver
│   ├── humidifier.c/.h     # Modes, relay control, and NVS persistence
│   ├── web_server.c/.h     # HTTP API and embedded web server
│   └── web
│       ├── index.html       # Dashboard markup and client-side logic
│       └── style.css        # Dashboard styles
├── docs
│   ├── README.md
│   ├── esp32-humidifier-schematic.png
│   ├── humidifier-architecture-diagram.png
│   ├── humidifier-dashboard.webp
│   └── humidifier-hardware.webp
└── sdkconfig.defaults
```
