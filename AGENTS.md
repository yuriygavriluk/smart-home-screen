<!-- Verified 2026-12-26 against the first commit. -->

# deye-playground

Smart home screen for a 4" ESP32-S3 touch panel (Guition ESP32-4848S040C_I), plus small Python scripts that read the same cloud services. It shows Deye inverter and Salus RT310i thermostat status. The firmware is Arduino C++ built with PlatformIO. Planning documents go in `_bmad-output/`.

## Policy

- Never print, log or commit the contents of `config.json`, `salus_config.json`, `grid-light-4inch/src/secrets.h` or `grid-light-4inch/src/salus_secrets.h`; they hold real logins. Show only whether a field is set.
- Never hand-edit generated files: `src/fonts_ui.h` comes from `tools/make_fonts.py`, `src/salus_secrets.h` from `tools/salus_secrets.py`.
- Do not retry a rejected Deye or Salus login in a loop; the account may lock.
- The clouds are only read. Ask before adding anything that changes the inverter or thermostat.

## Where things are

Firmware paths are relative to `grid-light-4inch/`.

- Changing the main screen or its tiles: `src/home.h`.
- Changing the gear menu, Wi-Fi setup or keyboard: `src/settings.h`.
- Changing Deye requests, start-up or the network task: `src/main.cpp`.
- Changing thermostat reading: `src/salus.h`; try it from the PC first with `salus.py`.
- Changing pins or display timing: `src/display.h`.
- Restoring the factory software: `D:\playground\IOT\backup\original-4848S040-firmware-16MB.bin`, written at `0x0`.
- The older round-display version is a separate project: `D:\playground\IOT\grid-light`.

## Running and verifying

- Run PlatformIO from PowerShell, not Git Bash; the toolchain is in `C:\pio`: `C:\pio\penv\Scripts\pio.exe run -d grid-light-4inch -e panel4`.
- Set `$env:PLATFORMIO_BUILD_CACHE_DIR='C:\pio\buildcache'` first. A full build takes 8-10 minutes, an incremental one about 40 seconds. Adding files or editing `platformio.ini` can trigger a full build.
- Install only the app, so the saved Wi-Fi is kept: `C:\pio\penv\Scripts\esptool.exe --chip esp32s3 --port COM11 --baud 460800 write-flash 0x10000 grid-light-4inch\.pio\build\panel4\firmware.bin`. Writing `firmware.factory.bin` at `0x0` erases the saved Wi-Fi.
- Check screen changes on the board: install the `screentest` build, run `tools/ui_test.py` (usage is at the top of the file), look at the captured images, then install `panel4` again.
- `screentest` talks at 460800 baud, `panel4` at 115200.
- Plain `python` is the Microsoft Store stub here. Use `%LOCALAPPDATA%\Programs\Python\Python312\python.exe`.
- After changing `salus_config.json`, run `tools/salus_secrets.py`, then build and install.

## Conventions that differ from defaults

- Cloud requests run only in `networkTask`; drawing and touch run only in `loop()`. They share data through `home`, guarded by `homeLock`.
- Set `wifiBusy` while changing Wi-Fi, so the network task pauses.
- Draw on `canvas` and push it once; drawing straight to `tft` flickers.
- Save a new Wi-Fi network only after it has connected; otherwise go back to the old one.
- Show old or missing data as grey "No data", never as the last known state.

## Known pitfalls

- Colours in `home.h` and `settings.h` are 24-bit `uint32_t` (`0xRRGGBB`). Do not pass `TFT_*` constants there: `TFT_WHITE` came out cyan.
- Do not name anything `Network`; it clashes with the ESP32 framework.
- GPIO 0 (BOOT) is a display data line and GPIO 19/20 are touch and display. Do not use them as a button or for USB.
- Cloud replies can arrive cut off. Check they are complete before treating data as missing.
- Serial reads above 460800 baud can drop bytes. Read large flash areas in 1 MB pieces with retries.
