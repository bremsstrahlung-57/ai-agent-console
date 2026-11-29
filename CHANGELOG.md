# Handheld Agent Console Changelog

## Unreleased

### 2026-11-29

- Added a PowerShell launcher for opening an OpenCode session or starting the handheld host. Both connect to the same local server. [Setup](README.md#review-live-opencode-requests)
- Added multi-project monitoring over one USB connection. The handheld can show up to three short shell requests, one per folder. A simulated test confirmed that two identical commands receive separate decisions. [Multi-project setup](README.md#watch-multiple-projects)

### 2026-11-28

- Added a 15-second idle screen that cycles through pictures and videos from `public/`. New tasks, control input, and changed host messages bring back the console. [Idle media setup](README.md#idle-screen)
- Compiled the ESP32-S3 sketch with both videos and the picture. A firmware simulation checked rotation, wake-up, and approval controls.
- Added a live OpenCode mode to the Python host. Confirmed a real shell permission request on the handheld over COM9 with OpenCode 2.2.0. [OpenCode setup and test](README.md#review-live-opencode-requests)
- Added **Allow once**, **Review on laptop**, and **OpenCode offline** labels to the console sketch. The sketch compiled for the ESP32-S3.
- Updated the USB demo for the current wiring and terminal-style display. The selected task now fills the whole row, and each redraw clears the full screen.
- Verified the board connection over native USB on COM9. Added the uv launch command and the display ground check to the README.
- Removed the separate encoder test and the generic Wokwi download note. The whole-console test covers encoder turns and knob presses.

### 2026-11-26

- Switched the display sketches to TFT_eSPI. Recorded the working ESP32-S3 wiring, 10 MHz SPI setting, and library fix for the reboot loop.
- Added a display color test, a display animation, and an on-screen rotary encoder test. The display color test and rotary encoder test passed on the board.
- Moved the encoder switch to GPIO14 and the Action button to GPIO16 to free GPIO6 and GPIO7 for the display.
- Replaced the earlier hardware check with a whole-console test for display colors, encoder turns, three button inputs, and the status LED.
- Completed the breadboard assembly. The status LED stayed dark during testing, and both push buttons stopped responding when the LED jumper was removed. [Open wiring check](README.md#open-wiring-check)

### 2026-11-25

- Added the initial handheld console prototype with a Wokwi simulation, wiring notes, and circuit drawings.
- Added a scripted USB approval demo with ESP32-S3 firmware and a Python host script for the laptop.
- Tried and removed a speaker prototype. The status LED is the planned alert.
