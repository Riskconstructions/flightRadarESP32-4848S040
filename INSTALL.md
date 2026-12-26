# Installing without building

You do not need PlatformIO or any coding tools.

## From the browser
Open the installer page, plug the board in by USB-C, click Install and pick its serial port. The page is published by this repository's GitHub Pages site (Settings > Pages > Source: GitHub Actions). It needs Chrome or Edge.

## From a downloaded file
1. Download `radar-esp32-4848S040-install.bin` from the latest release.
2. Install esptool (`pip install esptool`).
3. Run: `esptool.py --chip esp32-s3 write_flash 0x0 radar-esp32-4848S040-install.bin`

The other file, `radar-esp32-4848S040-app-only.bin`, is the program alone, for updating a board that already runs the radar.

If the board is not found, hold BOOT, tap RESET, release BOOT and try again.

## First start
The board asks for your Wi-Fi (2.4 GHz only) and your location. Swipe right on the radar for Settings: Wi-Fi, location, and under "Display and printer" the brightness, rotation, arm speed, airfield names, parked aircraft and your Bambu Lab printer's address, serial number and access code.

## Building it yourself
Open the folder in VS Code with PlatformIO and upload. Nothing needs configuring first. To change the built-in defaults, copy `include/config.example.h` to `include/config.local.h` and edit that. A build also writes `.pio/build/esp32-4848S040/firmware_merged.bin`.
