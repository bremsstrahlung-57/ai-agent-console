# Handheld Agent Console

## Project

A college prototype of a handheld console for supervising AI agents. Sagar is a third-year B.Tech AI & DS student in Delhi. The console shows task status, takes approval decisions through physical controls, and drives an alert LED when a request is waiting.

The ESP32-S3 handles the screen, encoder, buttons, and status light. The laptop host runs scripted demo requests or connects to a local OpenCode 2 server.

Use direct, dense language. Avoid filler and praise. Do not claim unimplemented features work.

## Hardware

- ESP32-S3-DevKitC-1 N16R8
- KMRTM28028-SPI, 2.8-inch 240×320 ILI9341 TFT (touch pins unused)
- KY-040-style rotary encoder
- Action and back buttons
- Status LED with 220-ohm resistor

The prototype is USB-powered and wired on a breadboard with jumpers.

### Board setup

Use the [pin map](hardware/PIN_MAP.md) and the [Arduino setup](README.md#arduino-setup) for the physical board. Both console modes use the native USB port with USB CDC enabled. The physical sketches use TFT_eSPI with the project's `User_Setup.h`.

Avoid GPIO 26–37, 0, 3, 45, 46, 19, and 20. Check the pin map before changing pin assignments.

## Device-host protocol

The host sends one JSON object per line over USB serial at 115200 baud.

- The device sends `hello` about once a second.
- The host replies with a `demo` message carrying the session ID and one `task` message per task. It also sends updates when task states change.
- The device sends `answer` with the session ID, task ID, and approval choice. The host accepts answers for waiting requests in the current session.
- In OpenCode mode, `demo` also carries `mode: "opencode"` and the connection or review status. The host changes its USB session ID to clear removed or replaced request rows.
- Changed snapshots and `wake` messages dismiss the idle screen. Repeated snapshots with the same data keep the connection active while the media plays.

## Status

- The [USB demo](README.md#run-the-usb-demo) works over COM9. The terminal-style firmware redraws the full 320×240 frame and fills the selected row from edge to edge. The host's Python dependencies are managed with uv under `host/`.
- A live shell permission request worked on the handheld over COM9 with OpenCode 2.2.0. Both decisions passed in a separate laptop test with simulated button presses. [OpenCode setup and test](README.md#review-live-opencode-requests)
- The [PowerShell launcher](host/start-opencode.ps1) opens an OpenCode session or starts the handheld host with `-Handheld`. Both modes passed simulated checks in PowerShell 7.
- The host can watch multiple project folders and show up to three short shell requests, one per folder. Separate decisions passed in a simulated test. [Multi-project setup](README.md#watch-multiple-projects)
- The physical LED and the push buttons with the LED jumper disconnected still need checking. [Open wiring check](README.md#open-wiring-check)
- After 15 seconds without a running task, pending request, or control input, the console shows the next picture or video from `public/`. The ESP32-S3 build and simulation passed. Playback on the physical display still needs checking. [Idle media setup](README.md#idle-screen)
- Use the [color test](README.md#check-the-display) to isolate display problems and the [console test](README.md#check-the-whole-console) to check the encoder, buttons, and LED together.
- The Wokwi sketch under `firmware/wokwi/sketch/` uses Adafruit GFX, Adafruit ILI9341, and its original wiring. Keep struct definitions before functions that use them to avoid Arduino auto-prototype errors.

## Repository layout

Keep each Arduino sketch in a matching folder under `firmware/`, PC scripts under `host/`, wiring notes under `hardware/`, circuit pictures under `docs/images/`, and the project report under `docs/`. Use the README for the display test and links to project files.
