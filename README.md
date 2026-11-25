# Handheld Agent Console

An ESP32-S3 handheld for checking AI agent status and answering approval requests. The laptop runs the agents. The minimum console uses a screen, a rotary encoder, two buttons, and a status LED.

**Current status:** The physical display is unverified. A USB demo with scripted tasks exists. Work on the minimum console depends on the display passing the test below.

## Check the display

1. Check the ILI9341 connections against the [pin map](hardware/pin_map.md) and [current circuit drawing](docs/images/agent-console-latest-updated.png).
2. Open the [display test](firmware/display_test/display_test.ino) in Arduino IDE. Use the Adafruit GFX and Adafruit ILI9341 libraries.
3. Select **ESP32S3 Dev Module**, **16 MB flash**, and **OPI PSRAM**. Upload through the board’s UART USB-C port.
4. Look for four steady vertical bars, from left to right, in red, green, blue, and white. This is the physical pass condition.

## Project files

| Location | Contents |
| --- | --- |
| [Firmware](firmware/) | Display test, hardware check, USB console demo, speaker experiment, and older Wokwi simulation |
| [Host scripts](host/) | Laptop side of the USB console demo and separate MP3 player |
| [Hardware](hardware/) | Current pin map, proposed speaker wiring, and archived circuit source |
| [Images](docs/images/) | Current wiring and earlier circuit drawings |
| [Project report](docs/report_file.docx) | College project report |
| [Project notes](AGENTS.md) | Build decisions, board settings, and verification status |
