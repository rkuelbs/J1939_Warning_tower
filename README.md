# HPU engine monitor

Milestone 1 firmware for Olimex ESP32-EVB-IND Rev L. Supplemental indication
only. Keep independent engine protection in service. **Bench validation and
Banner pinout verification are required before connection to the HPU.**

The monitor listens passively at 250 or 500 kbps. It never requests messages.
EEC1 from address 0 is the default RPM source. The tower starts red and cannot
go green without explicit range confirmation and fresh valid speed. There are
no factory-approved engine limits. The wired interface starts at
http://192.168.10.100/ on a private network.

## Build and test

Activate native ESP-IDF **v5.5.6** with ESP32 tools. In the project directory
run the following. Set target once on a fresh checkout.

```sh
idf.py set-target esp32
idf.py build
python tools/verify_wireless_disabled.py
tests/run.sh
# With python-can installed in a separate host environment
PYTHONPATH=. python3 tests/simulator.py
```

The binary is build/hpu.bin. The desktop tests use g++ and C++17 without
the SDK. CI defines separate host and target jobs. The simulator belongs
only on an isolated external bench PC.

## Runtime

The native TWAI ISR timestamps and queues frames. A priority 12 task decodes
into fixed storage. A watchdog-supervised priority 14 task evaluates RPM
every 20 ms using monotonic time. HTTP runs at lower priority and copies a
snapshot under a mutex. Flash commits run outside that lock. Engine monitoring
starts before Ethernet. Missing Ethernet does not select any wireless fallback.

Only RPM drives alarms. The other 14 signals are display-only. At zero the
stopped policy overrides range checks. Nonzero below runningRpm is STARTING
and still subject to limits after boot grace. Threshold crossings are inclusive.
Warning takes precedence over caution. Hysteresis expands the active band.
A new target must persist for the activation or recovery delay. While the first
out-of-range value is pending, the indication stays red. A required invalid
or expired sample after grace immediately overrides range decisions. Without
commissioning, UNCONFIGURED remains red and freshness is reported separately.

## Documentation

- [First board, Windows, recovery and replacement](docs/PROVISIONING.md)
- [Hardware design, open wiring checks and relay truth table](docs/HARDWARE.md)
- [Bench tests including PCAN](docs/BENCH_TEST.md)
- [Installed acceptance and record](docs/COMMISSIONING.md)
- [J1939 sources and units](docs/J1939_PARAMETERS.md)
- [API, configuration and persistence](docs/API.md)
- [Requirements and verification status](docs/REQUIREMENTS.md)

Next milestones include independent optional alarms and aggregation, DM1,
longer raw history, configurable network prefix/gateway/hostname and redundant
configuration storage. Diagnostics currently retain the latest frame and
selected EEC1. Relay states are commanded values. No physical board, lamp,
RF emission, real CAN traffic or installed operation has been validated.
