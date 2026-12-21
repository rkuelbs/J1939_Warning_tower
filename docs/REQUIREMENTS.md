# Implementation and verification matrix

| Requirement | Implementation | Check |
|---|---|---|
| Original ESP32, IDF 5.5.6, wired only | CMakeLists, sdkconfig.defaults, main/board_config.hpp | build, verify_wireless_disabled.py, physical RF and IR checks pending |
| Passive 250/500, no requests or ACK | main/main.cpp listen, disconnected TX, 64-frame ISR queue | ELF audit, bench scope and ACK checks pending |
| PGN, selected ECU, validity, zero, timeout | main/monitor.cpp Bus, Reading | tests/test.cpp decoding and statesTest |
| RPM caution, warning, stop policy, grace | Alarm and Monitor | alarms and statesTest, relay timing pending |
| Red NC, maintenance red test | main/main.cpp outputs, testRed | continuity and power tests pending |
| Config validation, export, commissioning | main/configuration.cpp, main/main.cpp load/save | configTest, bench NVS interruption and reboot pending |
| Ethernet, local UI and diagnostics | main/network.cpp and index.html | mocked browser checked, physical link and concurrent load pending |
| External simulator | tools/j1939_simulator.py | tests/simulator.py virtual transport, PCAN pending |
| Optional measurements | parameter registry, dashboard | selected decode tests, ECU validation pending |
| Per-signal limits and worst severity across signals, DM1, arbitrary IPv4 and hostname | deferred | future milestones |
