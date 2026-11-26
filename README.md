# Handheld Agent Console

An ESP32-S3 handheld for checking AI agent status and answering approval requests. The laptop runs the agents. The minimum console uses a screen, a rotary encoder, two buttons, and a status LED.

**Current status:** Hardware assembly is complete. The display and rotary encoder passed their board tests. The status LED and push buttons have an [open wiring check](#open-wiring-check). Next, update the USB approval demo for the current wiring and test it on the board.

## Check the display

1. Wire the 2.8-inch 240×320 ILI9341 display using the [display test pin map](hardware/pin_map.md#display-test).
2. Install TFT_eSPI in Arduino IDE and follow the [library setup](#tft_espi-setup).
3. Open the [color test](firmware/display_color_test/display_color_test.ino). Select **ESP32S3 Dev Module**, **16 MB flash**, and **OPI PSRAM**. Run **Sketch → Verify/Compile**, then upload through the board’s UART USB-C port.
4. The screen should repeat red, green, blue, then black with white `ESP32-S3 TFT OK` text, without rebooting. This sequence was observed on the board.

### TFT_eSPI setup

1. Copy the project’s [User_Setup.h](User_Setup.h) over `User_Setup.h` in the installed `TFT_eSPI` library folder. It selects `ILI9341_DRIVER`, `LOAD_GLCD`, and 10 MHz SPI. `LOAD_FONT4` is enabled for the library’s `Colour_Test` example. Leave `USE_FSPI_PORT` undefined.
2. In `TFT_eSPI/Processors/TFT_eSPI_ESP32_S3.h`, check the `#elif CONFIG_IDF_TARGET_ESP32S3` branch in the SPI port selection. If it says `#define SPI_PORT FSPI`, change that line to `#define SPI_PORT 2`. If it already says `#define SPI_PORT 2`, use the file as-is. [Upstream ESP32-S3 header](https://github.com/Bodmer/TFT_eSPI/blob/master/Processors/TFT_eSPI_ESP32_S3.h#L82-L83)
3. After a TFT_eSPI update, copy the project setup header again and recheck the ESP32-S3 branch before compiling.

The failing setup showed a white screen and rebooted with `StoreProhibited` at `EXCVADDR 0x00000010`. Adding `USE_FSPI_PORT` did not stop the reboot loop. The color test passed with `SPI_PORT 2` and `USE_FSPI_PORT` removed from the setup header.

The color test compiled with Arduino ESP32 core 4.0.0 and TFT_eSPI 2.5.43 with the port fix above.

## Check the rotary encoder

1. Connect the KY-040 using the [console controls pin map](hardware/pin_map.md#console-controls). Use CLK on GPIO4, DT on GPIO5, SW on GPIO14, VCC on 3V3, and GND on GND.
2. Open the [rotary encoder test](firmware/rotary_encoder_test/rotary_encoder_test.ino) in Arduino IDE. Use the same TFT_eSPI setup and board settings as the color test, then verify and upload.
3. The TFT starts at zero. Turn the knob both ways and check that the count changes in opposite directions. Press and release the knob to check that **Switch** shows **Pressed** and then **Released**.

## Check the whole console

1. Connect the encoder, the Action button on GPIO16, the Back button on GPIO15, and the status LED on GPIO21 using the [console controls pin map](hardware/pin_map.md#console-controls).
2. Verify and upload the [console test](firmware/console_test/console_test.ino) using the same TFT_eSPI setup and board settings as the color test.
3. Check the red, green, blue, and white strips at the bottom of the TFT. Turn the encoder both ways and check that its count changes. Press and release the knob, Action, and Back one at a time and check that each matching row changes.
4. Check that the physical LED turns on and off with the **Status LED** row every half second.

### Open wiring check

The TFT showed the commanded LED state changing on and off. The physical LED stayed dark during the GPIO21 blink test and when connected to 3V3 through the 220 Ω resistor. Both push buttons stopped responding when the LED jumper was disconnected. The cause is still unconfirmed. When testing resumes, check both buttons with the LED disconnected and a direct ESP32 ground connection for the buttons.

## Project files

| Location | Contents |
| --- | --- |
| [Firmware](firmware/) | Display, rotary encoder, and whole-console tests, display animation, USB console demo, and older Wokwi simulation |
| [Host scripts](host/) | Laptop side of the USB console demo |
| [Hardware](hardware/) | Current pin map and archived circuit source |
| [Images](docs/images/) | Earlier circuit drawings |
| [Project report](docs/report_file.docx) | College project report |
| [Changelog](CHANGELOG.md) | Project changes by date |
| [Project notes](AGENTS.md) | Build decisions, board settings, and verification status |
