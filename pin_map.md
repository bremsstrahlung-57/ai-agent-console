This reflects the current build plan. The circuit drawing still shows the earlier amplifier and speaker setup; those parts are not being used.

| Component | Pin | ESP32-S3 connection |
|---|---|---|
| ILI9341 display | VCC | 3V3 |
|  | GND | GND |
|  | CS | GPIO10 |
|  | RESET | GPIO9 |
|  | DC | GPIO8 |
|  | SDI (MOSI) | GPIO11 |
|  | SCK | GPIO12 |
|  | LED (backlight) | 3V3 |
|  | SDO (MISO) | GPIO13 |
|  | T_CLK, T_CS, T_DIN, T_DO, T_IRQ | Unconnected |
| KY-040 encoder | CLK | GPIO4 |
|  | DT | GPIO5 |
|  | SW | GPIO6 |
|  | + (VCC) | 3V3 |
|  | GND | GND |
| Talk button | One side | GPIO7 |
|  | Opposite side | GND |
| Back button | One side | GPIO15 |
|  | Opposite side | GND |
| Status LED | GPIO side | GPIO21 → 220 Ω resistor → LED anode (long leg) |
|  | Cathode (short leg) | GND |
| INMP441 microphone | VDD | 3V3 — do not connect to 5V |
|  | GND | GND |
|  | SCK | GPIO16 |
|  | WS | GPIO17 |
|  | SD | GPIO18 |
|  | L/R | GND |
