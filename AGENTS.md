# Handheld Agent Console

## Project

A college prototype of a handheld console for supervising AI agents. Sagar is a third-year B.Tech AI & DS student in Delhi. The display passed the color test. The minimum console should show agent status, allow agent selection and approval or denial, and blink the LED when a decision is needed.

The ESP32-S3 is a thin client for the screen, encoder, buttons, and status light. A laptop host runs the agent connections. The device is meant to make agent status visible at a glance, allow physical navigation and approval, and alert when an agent needs a decision. It does not replace a phone or claim to have a self-contained AI model.

Use direct, dense language. Avoid filler and praise. Do not claim unimplemented features work.

## Hardware

- ESP32-S3-DevKitC-1 N16R8
- KMRTM28028-SPI, 2.8-inch 240×320 ILI9341 TFT (touch pins unused)
- KY-040-style rotary encoder
- Action and back buttons
- Status LED with 220-ohm resistor

Hardware assembly is complete. The prototype is USB-powered and wired on a breadboard with jumpers. The status LED is intended to blink for alerts.

### Board setup

`hardware/pin_map.md` documents the verified display wiring and the current control pin assignments. The display uses CS 10, RESET 6, D/C 7, MOSI 11, SCK 12, and MISO 13. Connect display VCC to 5V, GND to GND, and LED to 3V3.

The rotary encoder uses CLK on GPIO4, DT on GPIO5, and SW on GPIO14. The action button uses GPIO16, the back button uses GPIO15, and the status LED uses GPIO21. Use opposite sides of a four-leg tactile switch.

Flash through the board's UART USB-C port. In Arduino IDE select ESP32S3 Dev Module, OPI PSRAM, and 16 MB flash. The display test, animation, rotary encoder test, and whole-console test use TFT_eSPI with the project’s `User_Setup.h`. Follow the README setup after updates and check that the ESP32-S3 branch uses `SPI_PORT 2`. The USB console demo and Wokwi sketch still use Adafruit GFX and Adafruit ILI9341.

Avoid GPIO 26–37, 0, 3, 45, 46, 19, and 20. Check the pin map before changing pin assignments.

## Device-host protocol

Earlier design for JSON messages over WebSocket (the existing demo uses USB serial):

- Host to device: `hello {agents}`, `agent.list {agents}`, `agent.state {agent,state}`, `agent.log {agent,text}`, `ask.request {agent,q}`
- Device to host: `focus {agent}`, `ask.answer {agent,approve}`

## Status

- The physical display cycled red, green, blue, then black with `ESP32-S3 TFT OK`, without rebooting. Repeat this check with `firmware/display_color_test/display_color_test.ino` and the display wiring in `hardware/pin_map.md`.
- The rotary encoder passed the on-screen test in `firmware/rotary_encoder_test/rotary_encoder_test.ino`. Use `firmware/console_test/console_test.ino` to check the assembled console. The LED and push button observations are recorded in the [open wiring check](README.md#open-wiring-check).
- `firmware/sketch_serial/` and `host/host_serial.py` implement a demonstration over USB with scripted tasks, status messages, and allow/deny buttons. Update the demo firmware to use the current pin map and TFT_eSPI setup, then test it on the board.
- The private web simulator and the older Wokwi prototype are earlier demonstrations. The Wokwi files are together in `firmware/wokwi/sketch/`. That sketch uses fake agents and retains the old talk overlay. Its diagram shows older wiring. Keep struct definitions before functions that use them to avoid Arduino auto-prototype errors.
- Real agent integration is pending. Earlier notes propose an aiohttp host and Claude Code approval and status hooks. The proposed WebSocket host and fake-agent scripts are absent. Use USB serial for the minimum console. Verify the scripted approval demo on the board, then connect one real agent.

## Repository layout

Keep each Arduino sketch in a matching folder under `firmware/`, PC scripts under `host/`, wiring notes under `hardware/`, circuit pictures under `docs/images/`, and the project report under `docs/`. Use the README for the display test and links to project files.
