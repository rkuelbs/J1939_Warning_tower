# First board on Windows

## Install and build

1. Start with the board isolated from CAN, relays, external power and battery.
   Check [hardware](HARDWARE.md) and the PCB revision. Use a known data USB cable
   matching the fitted connector. Use USB power alone for programming to avoid
   backfeeding. Do not parallel supplies without checking the actual board power path.
2. Install [Git for Windows](https://git-scm.com/download/win) and
   [VS Code](https://code.visualstudio.com/). In Extensions, install **Espressif IDF**
   published by Espressif Systems (espressif.esp-idf-extension).
3. In the command palette run **ESP-IDF: Open ESP-IDF Installation Manager**
   or the extension's setup wizard. Install **v5.5.6** with ESP32 tools and Python,
   using a short local path without spaces. Select that installation in the
   extension. For command-line use, open its ESP-IDF terminal or the matching
   ESP-IDF Command Prompt. For a manual Git installation in cmd.exe use

       cd C:\
       git clone --recursive --branch v5.5.6 https://github.com/espressif/esp-idf.git esp-idf
       cd esp-idf
       install.bat esp32
       export.bat

   Repeat export.bat from that directory in each fresh cmd session. Check
   `idf.py --version` reports ESP-IDF v5.5.6. Do not use Arduino.
4. Once the implementation is on the remote, clone it in a writable projects
   folder and open the directory with the top-level CMakeLists.txt. For local
   delivery copy this complete project directory instead.

       git clone https://github.com/rkuelbs/J1939_Warning_tower.git
       cd J1939_Warning_tower
       code .

5. Connect USB. Watch Device Manager → Ports (COM & LPT) while unplugging and
   reconnecting. If missing, try another cable and port, check hardware IDs and
   install the signed WCH CH341SER driver for the fitted CH340 family from
   [WCH](https://www.wch-ic.com/downloads/CH341SER_EXE.html) or Windows Update.
   Select **ESP-IDF: Select Port to Use**. Replace **COM5** everywhere below
   with the actual port.
6. Choose **ESP-IDF: Set Espressif Device Target** → **esp32**, then **Build your
   project**. Equivalent terminal commands from the repository root follow.

       idf.py set-target esp32
       idf.py build
       python tools/verify_wireless_disabled.py

   Set-target regenerates local build configuration and may move sdkconfig to
   sdkconfig.old. Neither building nor target selection writes to the board.
   Check for build completion, partition fit and a passing audit.

## Program and inspect

1. For a new board or intentional complete wipe, choose the extension's erase
   flash command or run `idf.py -p COM5 erase-flash`. This destroys **all**
   flash contents including saved NVS settings and unknown factory firmware.
   Never do this as a routine upgrade.
2. Use **Flash your project** via UART followed by **Monitor device**, or
   `idf.py -p COM5 flash monitor`. Ordinary flashing preserves NVS with this
   unchanged partition layout. Boot output is 115200 baud. Exit with Ctrl+].
3. Expect the IDF boot banner and project hpu version 0.2.0. On erased NVS
   look for "Missing or incompatible settings" and "CAN listen-only 250 kbps
   TX detached. Wi-Fi / BT off". Check the build revision in diagnostics. With
   no limits expect UNCONFIGURED, green off, both coils released, red lit only
   with independently powered verified wiring. RPM prints about once per second
   only with valid EEC1. Investigate any CAN failed, watchdog or ETH errors.
4. If the port is busy close other monitors. If synchronization fails check
   stable power, use a short data cable and reduce upload speed with
   `idf.py -p COM5 -b 115200 flash`. Try RST1 during connection. Stock BUT1
   is a user input. Use Olimex's revision-specific boot recovery instructions
   if automatic DTR/RTS entry fails. Never alter straps on an energized board.

## Wired setup

1. Use a direct Ethernet cable or isolated switch. Record the laptop's original
   adapter settings. In Windows run ncpa.cpl, open Ethernet properties, select
   TCP/IPv4 properties, set 10.68.10.10 and 255.255.255.0, leave gateway and
   DNS empty. Avoid conflicting routes and duplicate IPs. Check link LEDs.
2. Open http://10.68.10.200/ then /diagnostics. Check IP, board profile,
   reset reason, listen-only status, version and raw counts. Without data the
   speed should be a dash. HTTP is unencrypted. Use only a trusted isolated wire.
3. Open Configuration. Export JSON before edits. Enter the ECU address in
   decimal, speed limits, timing and running threshold. Use docs/bench.json
   only on the isolated bench. Expand each additional measurement under Signal
   alarms. Enter limits in the stated units. Blank fields disable individual
   limits. Check Monitor for limit checks and Required to also alarm on missing
   or invalid data. Choose Only when running for checks such as oil pressure
   that should pause while stopped or starting. Review the timeout and both
   failure severities. Review values, explicitly check the confirmation
   box when appropriate, hold BUT1 through Save configuration and the browser
   confirmation, then release it after success. Anyone on the wire can write
   while the button is held. Re-read /api/config and compare after RST1.
4. Change the last octet to a free address on 10.68.10.0/24 or choose DHCP
   on a network with a server. Save, release BUT1, reset under controlled
   conditions and reconnect at the new address or find the lease by MAC.
   CAN bitrate also changes at reset. Limits and source change live.
5. For a lost address, isolate the device, restore the laptop settings from
   step 1 for direct access, hold BUT1 through reset until the recovery log,
   release and visit 10.68.10.200. This temporarily overrides the network.
   Save corrected settings and reboot without holding the button. Restore the
   laptop's original network settings when finished.

## Service and replacement

Export the current JSON and diagnostic snapshot with the equipment record.
To restore factory settings without flashing, import [factory.json](factory.json),
review, save with BUT1 and restart. This clears commissioning. For replacement,
flash a clean isolated board, import the reviewed known-good JSON, verify its
confirmation and IP, then save and reset. Keep duplicate IPs isolated. For
upgrades back up first, compare schema and partition layout, build and flash
without erase.

**Upgrading from Milestone 1.** Export the old configuration first. The
firmware accepts schema 1 from NVS and maps the old default host 100 to
10.68.10.200. A custom host number such as 42 becomes 10.68.10.42. DHCP
remains DHCP. Check the new subnet for conflicts before reconnecting. Existing
RPM commissioning and thresholds carry over. All additional rules start off.
Check the dashboard and explicitly save to persist schema 2. Importing an old
JSON file also disables additional rules. A schema 2 selection of host 100
is preserved. Older firmware cannot read schema 2, so a rollback requires
restoring the old export and verifying commissioning. For a full wipe repeat the erase and initial procedure.
Repeat bench and installed checks on every replacement before service.

- [ ] Revision, supply, cable and COM port checked
- [ ] v5.5.6, esp32, build and audit passed
- [ ] Firmware revision, passive CAN and radio policy checked
- [ ] Address, export, limit confirmation and reboot verified
- [ ] Bench results, lamp wiring and commissioning record signed
