# Hardware documentation

## Project demo

<p align="center">
  <img src="gif-project.gif" alt="ESP32 Wi-Fi humidifier project demo" width="270">
</p>

## System architecture

![ESP32 humidifier system architecture](humidifier-architecture-diagram.png)

The ESP32 starts the I²C devices, loads the saved configuration from NVS,
creates the local Wi-Fi access point, and starts the embedded web server. The
main loop reads the AHT10 and updates both the OLED and the web dashboard. The
selected control mode drives the relay on GPIO26.

## Wiring schematic

![ESP32 humidifier wiring schematic](esp32-humidifier-schematic.png)

### Main connections

| Component | Connection |
| --- | --- |
| OLED VCC / GND | 3.3 V / GND |
| OLED SDA / SCL | GPIO32 / GPIO33 |
| AHT10 VCC / GND | 3.3 V / GND |
| AHT10 SDA / SCL | GPIO32 / GPIO33 |
| Relay VCC / GND / IN | 5 V / common GND / GPIO26 |
| Relay COM | 5 V supply positive |
| Relay NO | Humidifier positive input |
| Humidifier negative input | 5 V supply GND |

All I²C devices share the SDA and SCL lines. All GND symbols represent the
same common ground. Keep the humidifier current on the external 5 V power path
through the relay contacts; do not route it through the ESP32 board.

## Project screenshots

### Web dashboard

![ESP32 humidifier web dashboard](humidifier-dashboard.webp)

### Hardware assembly

![ESP32 humidifier hardware assembly](humidifier-hardware.webp)

> Verify the relay pinout, supply voltage, polarity, and current rating of the
> humidifier before connecting power.
