# Display test

Verified wiring for the KMRTM28028-SPI, a 2.8-inch 240×320 ILI9341 display. Use the [TFT_eSPI setup in the README](../README.md#tft_espi-setup).

| Component | Pin | ESP32-S3 connection |
|---|---|---|
| KMRTM28028-SPI | VCC | 5V/3V3 |
|  | GND | GND |
|  | CS | GPIO10 |
|  | RESET | GPIO6 |
|  | D/C | GPIO7 |
|  | SDI (MOSI) | GPIO11 |
|  | SCK | GPIO12 |
|  | LED (backlight) | 3V3 |
|  | SDO (MISO) | GPIO13 |
|  | T_CLK, T_CS, T_DIN, T_DO, T_IRQ | Unconnected |

## Console controls

| Component | Pin | ESP32-S3 connection |
|---|---|---|
| KY-040 encoder | CLK | GPIO4 |
|  | DT | GPIO5 |
|  | SW | GPIO14 |
|  | + (VCC) | 3V3 |
|  | GND | GND |
| Action button | One side | GPIO16 |
|  | Opposite side | GND |
| Back button | One side | GPIO15 |
|  | Opposite side | GND |
| Status LED | GPIO side | GPIO21 → 220 Ω resistor → LED anode (long leg) |
|  | Cathode (short leg) | GND |

Connect the ground side of both push buttons to ESP32 GND through a connection that stays in place when the status LED is disconnected.

The [USB demo sketch](../firmware/sketch_serial/sketch_serial.ino) still uses the pins in the [earlier circuit drawing](../docs/images/agent-console-latest-updated.png). Update its pin definitions before using it with this map.
