# Installation acceptance record

Qualified personnel only. Secure the machine against unexpected movement and
follow site isolation procedures. Do not provoke real engine faults.

1. With the monitor absent verify connector key and pin numbers against OEM
   drawings and [hardware notes](HARDWARE.md). Confirm ground, shield, polarity
   and voltage including starting. Obtain documented port current and fuse
   limits. Compare to measured worst-case load and inrush. Stop if unknown.
2. Check enclosure protection, ground routing, converter polarity and regulated
   5 V under load before connecting the board. Verify 12 V lamp supply, Banner
   drawing and individual inputs with a fused test supply. Verify relay NC/NO
   continuity, each indication and removal of 5 V. Complete [bench](BENCH_TEST.md)
   first, including passive behavior and wireless checks.
3. Confirm existing trunk termination, stub length and open CAN_T1. Use a
   PCAN adapter in verified listen-only mode, no added termination. Check 250
   and 500 kbps passively. Require consistent error-free extended frames. Log
   EEC1 PGN 61444 (PF F0, PS 04) and low identifier byte for each source.
   Check bytes 4–5 little-endian divided by eight against the panel. Identify
   the correct engine independently. Never run the simulator on this network.
4. Configure source and bitrate while isolated, reboot, leave confirmation
   off. Connect only after sign-off. Compare monitor, independent trace and
   panel at stopped, idle and normal speed. Record deviations and observed
   rates for each SPN over a representative interval. Set timeout with margin
   for the slowest expected update. Check error and drop counters. Missing
   broadcasts stay unavailable. No request frames will be sent.
5. Enter site-approved RPM thresholds, debounce, hysteresis, grace and stopped
   policy. Enable additional limits only for verified signals with approved
   ranges. Record canonical units, individual enable and required flags,
   running-only policy, timeout and severity settings. Verify engine-state
   gating and the highest severity with concurrent inputs. Confirm, save,
   export and verify. Test alarm paths with simulation or temporary approved test
   thresholds, then restore the signed values. With authorization isolate only
   the monitor stub to test timeout. Do not disturb trunk termination.
6. Disconnect Ethernet and verify monitoring, reconnect, power-cycle under
   controlled conditions, check settings, firmware revision and indication.
   Resolve unexplained resets, discrepancies, adverse bus effects or loss of
   indications before release. Retain independent engine protections.

## Wireless verification

Inspect the application, sdkconfig, build components and ELF with the audit
script. Confirm no Wi-Fi, Bluetooth, ESP-NOW, provisioning or RF startup in
boot logs. Check IR drive remains low with a scope. Exercise Ethernet loss
and reset. For independent RF evidence use suitable calibrated equipment in a
controlled environment, record background and powered spectra across startup,
steady operation and failures. The ESP32 still contains radios and an antenna.
Software checks alone cannot certify absence of emissions.

| Record | As commissioned |
|---|---|
| Date, site, HPU ID and engineer | |
| Board revision, transceiver, tower drawing and conductor map | |
| Power budget, polarity, protection and measured rails | |
| Firmware version, Git revision and IDF | |
| Termination, bitrate, source, PGNs and rates | |
| Stopped, idle and normal comparisons | |
| IP mode, address, mask, gateway (factory 10.68.10.200/24) | |
| Required signals, approved limits and authorization | |
| Timing, stopped behavior and lamp mode | |
| Test results, RF evidence, deviations and disposition | |
| Saved configuration and snapshot filenames, sign-off | |
