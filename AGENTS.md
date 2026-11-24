# Handheld Agent Console

## Project

A working prototype of a handheld console for supervising and talking to AI agents. Sagar is a third-year B.Tech AI & DS student in Delhi. The project is a college prototype, not a polished product.

The ESP32-S3 is a thin client for the screen, encoder, buttons, microphone, and status light. A laptop host runs the agent connections, speech recognition, and speech output. The device is meant to make agent status visible at a glance, allow physical push-to-talk, and alert when an agent needs a decision. It does not replace a phone or claim to have a self-contained AI model.

Use direct, dense language. Avoid filler and praise. Do not claim unimplemented features work.

## Hardware

- ESP32-S3-DevKitC-1 N16R8
- 2.8-inch ILI9341 SPI TFT; touch pins are unused
- KY-040-style rotary encoder
- INMP441 I2S microphone (two are planned)
- Talk and back buttons
- Status LED with 220-ohm resistor

The prototype is USB-powered and wired on a breadboard with jumpers; no soldering or battery stack is planned. Alerts use the blinking LED. The current build does not include an amplifier or speaker.

### Current circuit map

`pin_map.md` documents the circuit shown by `agent_ass.ckt` and `agent-assistance-archive-demo.png`.

| Part | ESP32-S3 connection |
|---|---|
| TFT | CS 10, DC 8, RESET 9, MOSI 11, SCK 12, MISO 13; backlight and VCC to 3V3 |
| Encoder | CLK 4, DT 5, SW 6; VCC to 3V3 |
| Talk button | GPIO 7 to GND; `INPUT_PULLUP` |
| Back button | GPIO 15 to GND; `INPUT_PULLUP` |
| Status LED | GPIO 21 through 220 Ω to LED anode; cathode to GND |
| INMP441 | SCK 16, WS 17, SD 18, L/R to GND; power from 3V3 |

Use opposite sides of a four-leg tactile switch, not adjacent legs. Flash through the board's UART USB-C port. Arduino IDE settings: ESP32S3 Dev Module, OPI PSRAM, 16 MB flash. Display libraries: Adafruit GFX and Adafruit ILI9341.

Avoid GPIO 26–37, 0, 3, 45, 46, 19, and 20. The TFT touch pins are not connected. Check the circuit drawing and pin table before changing pin assignments.

## Device-host protocol

JSON messages over WebSocket:

- Host to device: `hello {agents}`, `agent.list {agents}`, `agent.state {agent,state}`, `agent.log {agent,text}`, `ask.request {agent,q}`
- Device to host: `focus {agent}`, `ask.answer {agent,approve}`, `audio.start {agent}`, `audio.end {agent,transcript}`

## Status

### Done

- Web simulator published privately: https://claude.ai/artifact/XFb5zoaALtcAJsm58HZQ9G
- Wokwi firmware prototype in `sketch.ino`: lane list, encoder focus, yes/no approval screen, talk overlay, toast, fake agents, and protocol-shaped serial output.
- Full circuit drawing and pin map added: `agent_ass.ckt`, `agent-assistance-archive-demo.png`, and `pin_map.md`.
- Arduino auto-prototype issue was fixed by defining structs before functions that use them.

### In progress / not verified

- The host daemon and fake agent are described in the project notes as written, but `host_daemon.py` and `fake_agent.py` are not present in this workspace snapshot. Reconcile or restore those files before testing.
- The daemon is intended to use aiohttp for agent HTTP endpoints and the device WebSocket, with an optional token. Test it with the fake agent first.
- Claude Code integration is planned through HTTP hooks: PreToolUse for allow/deny approval and Notification/Stop for agent state. Voice commands require the host to launch agents, likely in headless mode or through the Agent SDK.
- No real-hardware bring-up or Wi-Fi/WebSocket test is recorded here. Wokwi cannot connect to the laptop host, so those checks require the physical board.
- Microphone capture, audio streaming, and Whisper transcription remain to be integrated on real hardware. Speech output runs on the laptop host; on-device speaker output is not planned.

### Next steps

1. Restore or confirm the daemon and fake-agent files, then test the host locally.
2. Connect Claude Code hooks to the daemon and verify state and approval messages.
3. Bring up the physical device in stages: display, encoder/buttons, LED, microphone, then Wi-Fi/WebSocket firmware replacing the fake agents in `tick()`.
4. Add microphone audio streaming and Whisper transcription.

## File guide

- `agent_ass.ckt`, `agent-assistance-archive-demo.png`, `pin_map.md`: current physical circuit reference.
- `sketch.ino`: current Wokwi UI/input prototype; it still uses fake agents and serial output.
- `diagram.json`, `libraries.txt`, `wokwi-project.txt`: older Wokwi simulation files. They do not describe the full physical audio circuit.
