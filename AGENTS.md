<!-- Verified 2026-12-27. -->

# deye-playground

Smart home screen for a 4" ESP32-S3 touch panel (Guition ESP32-4848S040C_I), plus small Python scripts that read the same cloud services. It shows Deye inverter and Salus RT310i thermostat status. The firmware is Arduino C++ built with PlatformIO. Planning documents go in `_bmad-output/`.

## Policy

- Never print, log or commit the contents of `config.json`, `salus_config.json`, `deye_local.json` or `grid-light-4inch/device_logins.json`; they hold real logins and private data. Show only whether a field is set.
- The repository and its releases are public. Never put a login, address, email, serial number or Wi-Fi name in the source, tests or commit messages. The board keeps them in its own memory (`src/logins.h`). `tools/private_values.py` checks all of git.
- Never commit, copy or print the signing key `%USERPROFILE%\.smart-home-screen\update-key.pem`.
- Publish a release only when the user asks for it. Boards install it by themselves within about 10 minutes, without a tap: run the PC checks first, and the board checks when it is on USB.
- Never hand-edit generated files: `src/fonts_ui.h` comes from `tools/make_fonts.py`, `src/places.h` from `tools/make_places.py`.
- Do not retry a rejected Deye or Salus login in a loop; the account may lock.
- The Twinkly lamp may be switched only by a tap on the screen; ask before switching it in a test.
- The clouds are only read, with one exception: a tap may set the thermostat's temporary temperature (`src/climate_page.h`). Never write its schedule. Ask before adding anything else that changes the inverter or thermostat, and before changing the real one in a test.

## Where things are

Firmware paths are relative to `grid-light-4inch/`.

- Changing the main screen or its tiles: `src/home.h`.
- Changing the gear menu, Wi-Fi setup or keyboard: `src/settings.h`.
- Changing Deye requests, start-up or the network task: `src/main.cpp`.
- Changing the thermostat page (schedule, temperature for now): `src/climate_page.h`.
- Changing thermostat reading: `src/salus.h`; try it from the PC first with `salus.py`.
- Changing the battery chart behind the Deye tile: `src/battery.h`.
- Changing the Yasno outage schedule: `src/yasno.h`; its page with all days: `src/cuts.h`.
- Changing the air raid alerts: `src/alerts.h` (requests); the tile and its page: `src/alert_page.h`.
- Changing the location, which alerts and weather share: `src/location.h`; its page in the settings: `src/location_page.h`.
- Changing the temperature outside: `src/weather.h`.
- Adding an app or changing the games: `src/apps.h` (list and 2048), `src/pairs.h` (Animals), `src/brown_card.h` (Brown card, English for a child), `src/city_drive.h` (3D driving), `src/twinkly.h` (Twinkly lamp).
- Changing updates over Wi-Fi: `src/self_update.h`; publishing a version: `tools/release.py`.
- Changing pins or display timing: `src/display.h`.
- Restoring the factory software: `D:\playground\IOT\backup\original-4848S040-firmware-16MB.bin`, written at `0x0`.
- The older round-display version is a separate project: `D:\playground\IOT\grid-light`.

## Running and verifying

- Run PlatformIO from PowerShell, not Git Bash; the toolchain is in `C:\pio`: `C:\pio\penv\Scripts\pio.exe run -d grid-light-4inch -e panel4`.
- Set `$env:PLATFORMIO_BUILD_CACHE_DIR='C:\pio\buildcache'` first. A full build takes 8-10 minutes, an incremental one about 40 seconds. Adding files or editing `platformio.ini` can trigger a full build.
- Install over USB, keeping the saved Wi-Fi and logins: `C:\pio\penv\Scripts\esptool.exe --chip esp32s3 --port COM11 --baud 460800 write-flash 0xe000 C:\pio\packages\framework-arduinoespressif32\tools\partitions\boot_app0.bin 0x10000 grid-light-4inch\.pio\build\panel4\firmware.bin`. Without the `0xe000` part the board may keep starting the version it got over Wi-Fi. Writing `firmware.factory.bin` at `0x0` erases the saved Wi-Fi and logins.
- Publish a new version: `C:\pio\penv\Scripts\python.exe grid-light-4inch\tools\release.py 1.1.0 "What is new"`, on a clean `main`. Use `--dry-run` first.
- Check on the PC, without the board: `tools/pc_test/run.py OUTDIR` runs the real program with made-up replies and saves the screens. It needs Python packages `pillow` and `ziglang`. It does not test memory, speed, touch or real Wi-Fi.
- Check screen changes on the board: install the `screentest` build, run `tools/ui_test.py` (usage is at the top of the file), look at the captured images, then install `panel4` again.
- `screentest` talks at 230400 baud, `panel4` at 115200.
- Plain `python` is the Microsoft Store stub here. Use `%LOCALAPPDATA%\Programs\Python\Python312\python.exe`.
- After changing `salus_config.json` or `device_logins.json`, or erasing the flash, run `tools/device_logins.py` with the board on USB. No build is needed.
- After cloning, turn on the check before each push: `git config core.hooksPath .githooks`.

## Conventions that differ from defaults

- Cloud requests run only in `networkTask`; drawing and touch run only in `loop()`. They share data through `home`, guarded by `homeLock`.
- Set `wifiBusy` while changing Wi-Fi, so the network task pauses.
- Draw on `canvas` and push it once; drawing straight to `tft` flickers.
- Save a new Wi-Fi network only after it has connected; otherwise go back to the old one. `rememberWifi` in `src/settings.h` keeps the last six; do not rely on the framework saving them.
- Show old or missing data as grey "No data", never as the last known state.

## Known pitfalls

- Colours in `home.h` and `settings.h` are 24-bit `uint32_t` (`0xRRGGBB`). Do not pass `TFT_*` constants there: `TFT_WHITE` came out cyan.
- Do not name anything `Network`, or a file `update.h`; they clash with the ESP32 framework.
- `verifyRollbackLater` must stay `extern "C"`. Without it a crashing update is never undone; test with a version ending in `.99`, which crashes in the `screentest` build.
- GPIO 0 (BOOT) is a display data line and GPIO 19/20 are touch and display. Do not use them as a button or for USB.
- In replies of alerts.in.ua a city has two numbers (its community, and that plus 5000), and `location_oblast_uid` is not the region's number. Match with `covers` in `src/alerts.h`.
- Yasno gives streets and houses new numbers now and then, and an old number may then mean another street. Look the address up by name each time; never store those numbers. An address it does not know is not an error.
- The thermostat keeps a temporary temperature until somebody ends it. `endHold` does so when the next step of the schedule starts; do not remove it.
- Ask alerts.in.ua at most 8 times a minute from one network; more can block the token.
- Cloud replies can arrive cut off. Check they are complete before treating data as missing.
- Serial reads above 460800 baud can drop bytes. Read large flash areas in 1 MB pieces with retries.
