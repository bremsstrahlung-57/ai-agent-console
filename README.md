# Handheld Agent Console

An ESP32-S3 handheld with a terminal-style task list and physical controls for reviewing requests. The Python host runs three scripted demo tasks or shows permission requests from local OpenCode projects over USB.

**Current status** — A live OpenCode 2.2.0 shell permission request worked on the handheld over native USB on COM9. The scripted demo is still available. The physical LED and the push buttons with the LED jumper disconnected remain an [open wiring check](#open-wiring-check).

## Run the USB demo

1. Follow the [pin map](hardware/PIN_MAP.md) and [Arduino setup](#arduino-setup). Upload [sketch_serial.ino](firmware/sketch_serial/sketch_serial.ino) through the connector labeled **USB**. The screen should show **Waiting for host**.
2. Close Arduino's Serial Monitor. With uv installed, run this from the repo root. Replace `COM9` if Arduino lists a different port.

   ```powershell
   uv run --project host host/host_serial.py COM9
   ```

3. Turn the knob to select a task. Press the knob or **Action** to open it. On a waiting request, turn the knob to choose **Deny** or **Approve**, then press **Action** to send your choice. **Back** returns to the list.
4. Press **Ctrl+C** to stop the host and free the port before uploading again. Rerun the command to start a fresh demo.

For a terminal-only run, use `uv run --project host host/host_serial.py none`. Enter `<task> y` or `<task> n` when each request appears.

## Review live OpenCode requests

Use OpenCode 2.2, uv, and a model that can call tools. The launcher was tested in PowerShell 7. The project includes a rule that asks for permission before `git status --short`. [OpenCode configuration](opencode.jsonc)

1. Plug the ESP32 into its native USB port and close Arduino's Serial Monitor. The demo firmware can handle live requests and calls the approval button **Approve**. The updated sketch labels the screen **OpenCode** and calls the button **Allow once**.
2. From the repo root, start the local OpenCode server. Keep this window open and use the password it prints in the next two steps.

   ```powershell
   opencode serve --hostname 127.0.0.1 --port 4096
   ```

3. In a second PowerShell window in the repo root, open the OpenCode terminal with the [launcher](host/start-opencode.ps1). Enter the server password when prompted. If needed, use `/connect` and `/models` to select a model. [Provider setup](https://opencode.ai/docs/providers/#setup)

   ```powershell
   .\host\start-opencode.ps1
   ```

4. In a third PowerShell window in the repo root, start the Python host. If Arduino shows a port other than `COM9`, pass it with `-Port`. Wait for `Console connected.` and `OpenCode connected.`

   ```powershell
   .\host\start-opencode.ps1 -Handheld
   ```

5. Ask OpenCode to run exactly `git status --short` using its shell tool. Open the request on the handheld, turn the knob to **Deny**, and press **Action**. OpenCode should report that permission was denied. Repeat the prompt and choose **Approve** or **Allow once**. The command should run.

### Watch multiple projects

Keep the same OpenCode server running and set the permission rule in each project's `opencode.jsonc`. Use a separate PowerShell window for each OpenCode session. From the console repo, open the other project with `-Directory`.

```powershell
.\host\start-opencode.ps1 -Directory 'D:\Projects\ai-cards'
```

Stop the Python host with Ctrl+C, then restart it with a comma-separated list of all project folders. Keep one host running for the handheld.

```powershell
.\host\start-opencode.ps1 -Handheld -Directory 'D:\Projects\iiot_project','D:\Projects\ai-cards'
```

The launcher defaults to the current folder. Both modes accept `-Password $serverPassword` if you already have the password in a PowerShell variable, or use `$env:OPENCODE_PASSWORD` if it is set. Otherwise the launcher prompts for the password and hides what you type.

The screen shows up to three requests, one short shell request per project, with the folder name on each row. Use the OpenCode terminal for file edits, longer or multiple commands, several pending requests in the same project, or when all three rows are in use. A decision in the terminal clears the matching handheld request. If USB disconnects, you can still answer in OpenCode.

To check request handling without the handheld, run `python -m unittest discover -s host` from the repo root.

See the [OpenCode server setup](https://opencode.ai/docs/cli/web/#standalone) and [permissions reference](https://opencode.ai/docs/permissions/#approvals).

## Idle screen

After 15 seconds without an active task or control input, the handheld shows the next picture or video from `public/`. It cycles through videos first and then pictures, in filename order within each group. Videos loop silently at 10 frames per second. A knob turn, button press, new task, or changed host message brings back the console. Routine USB connection checks let the idle screen keep playing.

To add or remove media, update the files in `public/` and run this from the repo root with FFmpeg on your PATH.

```powershell
python host/prepare_idle_media.py
```

The script rebuilds `idle_media.h`. Upload `sketch_serial.ino` again to use the new files. It accepts JPG, PNG, WebP, and BMP pictures, plus MP4, MOV, WebM, MKV, AVI, M4V, and GIF clips. If the files exceed the flash budget, shorten a clip or remove some media and run the script again.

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

1. Wire the [console controls](hardware/PIN_MAP.md#console-controls) and upload the [console test](firmware/console_test/console_test.ino).
2. Check the four color strips. Turn the encoder both ways and confirm the count increases and decreases. Press and release the knob, **Action**, and **Back** one at a time and check that each matching row changes.
3. Check that the physical LED turns on and off with the **Status LED** row every half second.

### Open wiring check

The TFT showed the commanded LED state changing on and off. The physical LED stayed dark during the GPIO21 blink test and when connected to 3V3 through the 220 Ω resistor. Both push buttons stopped responding when the LED jumper was disconnected. The cause is still unconfirmed. When testing resumes, check both buttons with the LED disconnected and a direct ESP32 ground connection for the buttons.

## Project files

| Location | Contents |
| --- | --- |
| [Firmware](firmware/) | USB demo and OpenCode console, color and whole-console tests, and ASCII display animation |
| [Host](host/) | Python host, PowerShell launcher, OpenCode tests, and uv dependency files |
| [Idle media](public/) | Source pictures and videos for the console's idle screen |
| [Hardware](hardware/) | Current pin map and archived circuit source |
| [Images](docs/images/) | Earlier circuit drawings |
| [Wokwi prototype](firmware/wokwi/sketch/) | Earlier simulation with its original wiring |
| [Project report](docs/Handheld%20Agent%20Console%20-%20Mini%20Project%20Report.docx) | College project report |
| [Changelog](CHANGELOG.md) | Project changes by date |
| [Project notes](AGENTS.md) | Build decisions, board settings, and verification status |
