# Wired Speaker Add-on Pin Map

This is a proposed add-on for the ESP32-S3-DevKitC-1 N16R8. It does not change the current wiring documented in [the current pin map](pin_map.md).

## Parts

- MAX98357A I2S mono amplifier breakout
- One passive 4–8 Ω speaker
- One additional KY-040-style rotary encoder for audio controls
- Jumper wires

## Connections

| MAX98357A pin | ESP32-S3 / speaker connection |
|---|---|
| VIN | 3V3 |
| GND | GND (shared with ESP32-S3) |
| BCLK / BCK | GPIO16 |
| LRC / LCK / WS | GPIO17 |
| DIN | GPIO18 |
| SPK+ | Speaker positive terminal |
| SPK− | Speaker negative terminal |

## Audio controls

The existing encoder on GPIO4–6 remains for navigation. Connect a second encoder for the speaker controls:

| Audio encoder pin | ESP32-S3 connection |
|---|---|
| CLK | GPIO1 |
| DT | GPIO2 |
| SW | GPIO14 to GND; use `INPUT_PULLUP` |
| VCC / + | 3V3 |
| GND | GND (shared with ESP32-S3) |

GPIO1, GPIO2, and GPIO14 are available in the current pin map. Rotate to change volume and press the encoder switch to toggle play/pause. The standalone sketch in [the speaker sketch](../firmware/speaker_test/speaker_test.ino) receives PCM audio over USB serial; it is not integrated into the main console firmware.

GPIO16, GPIO17, and GPIO18 are available in the current pin map. The I2S amplifier drives the speaker; do not connect the speaker directly to ESP32 GPIO pins. Connect the speaker only between `SPK+` and `SPK−`, not from either output to GND.

This is a mono output for beeps or audio playback. The speaker, amplifier, and second encoder are not part of the current build and have not been tested on the hardware.

## Play an MP3 from the PC

1. Flash [the speaker sketch](../firmware/speaker_test/speaker_test.ino) to the ESP32-S3.
2. Close Arduino Serial Monitor so the PC player can open the port.
3. From the repository root, run `python host/pc_mp3_player.py COM5`, replacing `COM5` with the ESP32 UART port.
4. Choose an MP3 in the file picker. Turn the encoder to change volume and press it to pause or resume.

The PC player uses FFmpeg to decode MP3 to 22.05 kHz mono PCM and sends it at 921600 baud. It requires FFmpeg on PATH and `pyserial` (`python -m pip install pyserial`). The PC decodes the file; the ESP32 needs no MP3 decoder or SD card.
