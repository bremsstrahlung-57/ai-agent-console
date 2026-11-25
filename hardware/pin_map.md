This reflects the latest wiring in [the current circuit drawing](../docs/images/agent-console-latest-updated.png). Older circuit drawings are archive references.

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
| Action button | One side | GPIO7 |
|  | Opposite side | GND |
| Back button | One side | GPIO15 |
|  | Opposite side | GND |
| Status LED | GPIO side | GPIO21 → 220 Ω resistor → LED anode (long leg) |
|  | Cathode (short leg) | GND |
