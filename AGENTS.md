# Handheld Agent Console

## Project

A college prototype of a handheld console for supervising AI agents. Sagar is a third-year B.Tech AI & DS student in Delhi. First confirm the physical display shows all four steady color bars. If it passes, continue with the original minimum console: show agent status, select an agent, approve or deny a request, and blink the LED when a decision is needed. Discuss the next implementation step after the display result.

The ESP32-S3 is a thin client for the screen, encoder, buttons, and status light. A laptop host runs the agent connections. The device is meant to make agent status visible at a glance, allow physical navigation and approval, and alert when an agent needs a decision. It does not replace a phone or claim to have a self-contained AI model.

Use direct, dense language. Avoid filler and praise. Do not claim unimplemented features work.

## Hardware

- ESP32-S3-DevKitC-1 N16R8
- 2.8-inch ILI9341 SPI TFT; touch pins are unused
- KY-040-style rotary encoder
- Action and back buttons
- Status LED with 220-ohm resistor

The prototype is USB-powered and wired on a breadboard with jumpers; no soldering or battery stack is planned. Alerts use the blinking LED. The current build has no microphone, amplifier, or speaker.

The separate wired-audio experiment is a MAX98357A I2S amplifier, one 4–8 Ω speaker, and a second KY-040-style encoder for volume and play/pause. Proposed connections are documented separately in `hardware/speaker_pin_map.md`; `hardware/pin_map.md` remains the map for the current build and the first encoder remains assigned to navigation.

### Current circuit map

`hardware/pin_map.md` documents the latest wiring shown in `docs/images/agent-console-latest-updated.png`. `hardware/archive/agent_ass.ckt` and the archive demo images are older circuit references.

| Part | ESP32-S3 connection |
|---|---|
| TFT | CS 10, DC 8, RESET 9, MOSI 11, SCK 12, MISO 13; backlight and VCC to 3V3 |
| Encoder | CLK 4, DT 5, SW 6; VCC to 3V3 |
| Action button | GPIO 7 to GND; `INPUT_PULLUP` |
| Back button | GPIO 15 to GND; `INPUT_PULLUP` |
| Status LED | GPIO 21 through 220 Ω to LED anode; cathode to GND |

Use opposite sides of a four-leg tactile switch, not adjacent legs. Flash through the board's UART USB-C port. Arduino IDE settings: ESP32S3 Dev Module, OPI PSRAM, 16 MB flash. Display libraries: Adafruit GFX and Adafruit ILI9341.

Avoid GPIO 26–37, 0, 3, 45, 46, 19, and 20. The TFT touch pins are not connected. Check the circuit drawing and pin table before changing pin assignments.

## Device-host protocol

Earlier design for JSON messages over WebSocket (the existing demo uses USB serial):

- Host to device: `hello {agents}`, `agent.list {agents}`, `agent.state {agent,state}`, `agent.log {agent,text}`, `ask.request {agent,q}`
- Device to host: `focus {agent}`, `ask.answer {agent,approve}`

## Status

- The physical display result is unknown. Use `firmware/display_test/display_test.ino` and the wiring in `hardware/pin_map.md`. The pass condition is visible, steady red, green, blue, and white bars. Serial output alone only confirms that the sketch reached the print statement.
- `firmware/hardware_check/` contains a separate sketch for checking the board peripherals. Physical controls and the LED still need verification.
- `firmware/sketch_serial/` and `host/host_serial.py` implement a demonstration over USB with scripted tasks, status messages, and allow/deny buttons. Operation on the physical console is unverified.
- The private web simulator and the older Wokwi prototype are earlier demonstrations. The Wokwi files are together in `firmware/wokwi/sketch/`. That sketch uses fake agents and retains the old talk overlay. Its diagram shows older wiring. Keep struct definitions before functions that use them to avoid Arduino auto-prototype errors.
- Real agent integration is pending. Earlier notes propose an aiohttp host and Claude Code approval and status hooks. The proposed WebSocket host and fake-agent scripts are absent. The connection method for the minimum console is still open.
- Speaker playback is a separate, unverified experiment using `firmware/speaker_test/`, `host/pc_mp3_player.py`, and `hardware/speaker_pin_map.md`. Audio and voice are outside the minimum console.

## Repository layout

Keep each Arduino sketch in a matching folder under `firmware/`, PC scripts under `host/`, wiring notes under `hardware/`, circuit pictures under `docs/images/`, and the project report under `docs/`. Use the README for the display test and links to project files.
