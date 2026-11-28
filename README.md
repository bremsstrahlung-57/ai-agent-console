# Handheld Agent Console

An ESP32-S3 handheld with a terminal-style task list and physical controls for reviewing requests. The laptop hosts three scripted demo tasks over USB. Real agent integration is pending.

**Current status:** The host received the board's startup message and sent all three demo requests on COM9. The display and encoder passed their hardware tests. The status LED and push buttons have an [open wiring check](#open-wiring-check).

## Run the USB demo

1. Follow the [pin map](hardware/pin_map.md) and [Arduino setup](#arduino-setup). Upload [sketch_serial.ino](firmware/sketch_serial/sketch_serial.ino) through the connector labeled **USB**. The screen should show **Waiting for host**.
2. Close Arduino's Serial Monitor. With uv installed, run this from the repo root. Replace `COM9` if Arduino lists a different port.

   ```powershell
   uv run --project host host/host_serial.py COM9
   ```

3. Turn the knob to select a task. Press the knob or **Action** to open it. On a waiting request, turn the knob to choose **Deny** or **Approve**, then press **Action** to send your choice. **Back** returns to the list.
4. Press **Ctrl+C** to stop the host and free the port before uploading again. Rerun the command to start a fresh demo.

For a terminal-only run, use `uv run --project host host/host_serial.py none`. Enter `<task> y` or `<task> n` when each request appears.

## Arduino setup

Select **ESP32S3 Dev Module**, **16 MB flash**, and **OPI PSRAM**. For the connector labeled **USB**, set **USB Mode → Hardware CDC and JTAG** and **USB CDC On Boot → Enabled**. If the host stays at **Waiting for the console to connect...**, check that these settings were used for the upload.

### TFT_eSPI setup

1. Install TFT_eSPI in Arduino IDE. Copy the project's [User_Setup.h](User_Setup.h) over the file with the same name in the installed library. It sets the ILI9341 driver and 10 MHz SPI. Leave `USE_FSPI_PORT` undefined.
2. In `TFT_eSPI/Processors/TFT_eSPI_ESP32_S3.h`, check the `#elif CONFIG_IDF_TARGET_ESP32S3` branch in the SPI port selection. If it says `#define SPI_PORT FSPI`, change that line to `#define SPI_PORT 2`. Repeat these checks after a library update. [Upstream ESP32-S3 header](https://github.com/Bodmer/TFT_eSPI/blob/master/Processors/TFT_eSPI_ESP32_S3.h#L82-L83)

The color test passed on Arduino ESP32 core 4.0.0 and TFT_eSPI 2.5.43. The SPI port change fixed a white screen and a reboot loop with `StoreProhibited` at `EXCVADDR 0x00000010`.

## Check the display

Upload the [color test](firmware/display_color_test/display_color_test.ino) with the [Arduino setup](#arduino-setup) above. The screen should cycle red, green, blue, then black with white `ESP32-S3 TFT OK` text.

### Backlight on with a blank screen

Unplug USB before touching the wiring. Check for a secure connection from **TFT GND** to **ESP32 GND**, including any jumper from the ESP32 to the breadboard ground rail. Reconnect USB and check for **Waiting for host** or the color test pattern, depending on the sketch loaded.

## Check the whole console

1. Wire the [console controls](hardware/pin_map.md#console-controls) and upload the [console test](firmware/console_test/console_test.ino).
2. Check the four color strips. Turn the encoder both ways and confirm the count increases and decreases. Press and release the knob, **Action**, and **Back** one at a time and check that each matching row changes.
3. Check that the physical LED turns on and off with the **Status LED** row every half second.

### Open wiring check

The TFT showed the commanded LED state changing on and off. The physical LED stayed dark during the GPIO21 blink test and when connected to 3V3 through the 220 Ω resistor. Both push buttons stopped responding when the LED jumper was disconnected. The cause is still unconfirmed. When testing resumes, check both buttons with the LED disconnected and a direct ESP32 ground connection for the buttons.

## Project files

| Location | Contents |
| --- | --- |
| [Firmware](firmware/) | USB demo, color and whole-console tests, and ASCII display animation |
| [Host](host/) | Python demo host and uv dependency files |
| [Hardware](hardware/) | Current pin map and archived circuit source |
| [Images](docs/images/) | Earlier circuit drawings |
| [Wokwi prototype](firmware/wokwi/sketch/) | Earlier simulation with its original wiring |
| [Project report](docs/report_file.docx) | College project report |
| [Changelog](CHANGELOG.md) | Project changes by date |
| [Project notes](AGENTS.md) | Build decisions, board settings, and verification status |
