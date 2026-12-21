# Isolated bench acceptance

Use a standalone bus physically disconnected from the HPU. Place one 120 Ω
resistor at each trunk end, no extra termination on stubs. With power removed
expect about 60 Ω across H/L. Leave CAN_T1 open unless intentionally using its
120 Ω as one end. Connect a PCAN USB transmitter, a separate active CAN node
that acknowledges valid traffic, and the short monitor stub. Provide compatible
grounds and check adapter pinouts. Two silent devices cannot ACK the transmitter.
Never enable a normal CAN mode on the monitor to work around missing ACKs.

1. Follow [provisioning](PROVISIONING.md). Verify red by continuity or approved
   test lamps first. Use the isolated lamp supply only after [wiring](HARDWARE.md)
   verification. Scope TXD high, including reboot. Independently verify silence
   with a CAN analyzer on an isolated test segment capable of observing ACK slots.
   Removing the active peer in a controlled one-shot test should leave no ACK
   from the monitor. Stop before repeated errors drive the transmitter bus-off.
2. Install PEAK's signed PCAN USB driver and PCAN-Basic for the host OS and
   Python 3.11+ with pip. Close PCAN-View if it holds the channel. From the project
   root on Windows run

       py -m pip install python-can
       py tools/j1939_simulator.py --interface pcan --channel PCAN_USBBUS1 --bench --scenario

   On Linux with a SocketCAN capable adapter, set the matching bitrate before use.

       sudo ip link set can0 down
       sudo ip link set can0 type can bitrate 250000
       sudo ip link set can0 up
       python3 tools/j1939_simulator.py --interface socketcan --channel can0 --bench --scenario

   The default virtual interface sends nothing to hardware. For PCAN at
   500 kbps add --kbps 500. For SocketCAN change the link bitrate too.
   Match the ACK peer and reboot the monitor after saving a bitrate change.
3. Import bench.json, inspect, confirm and save. **Illustrative limits only.**
   At 1800 RPM expect bytes 40 38 at positions 4–5, raw 14400, valid,
   RUNNING and green after grace. Confirm 80 °C and 360 kPa. Verify each
   relay command and measured contact. Hold BUT1 in NORMAL after ten seconds
   and request the red test from Diagnostics. Verify return after three seconds
   and cancellation on an alarm. Allow ten seconds after the test before retry.
4. Without --scenario enter individual RPM numbers or the commands below and
   press Enter. Use quit to exit. The automatic sequence holds each step four
   seconds. All three PGNs repeat at roughly 20 Hz for convenience.

| Stimulus | Expected after timing settles |
|---|---|
| 0, 200, 600, 1800 | stopped warning, starting low warning, running low warning, normal |
| 1500, 1300, 1800 | caution, warning, recovery |
| 0 after normal, 2300 | stopped warning then high warning |
| na, error, reserved | distinct invalid RPM states, communication fault |
| no-rpm, loss | EEC1 stops then all traffic stops, stale RPM after 1000 ms |
| 1800 | recovery with fresh data |

5. At 1600 hold for 300 ms to activate caution. Return to 1625 and verify
   it stays active. At 1626 expect recovery after 1000 ms. Try solid and
   slow flash. Verify changed stopped policy only on the bench. Repeat with
   --source 0x17 and check discovery without updating source 0 telemetry. Set
   source 23 to select it. Options --coolant and --oil take °C and kPa.
6. Check invalid saves, release-button rejection, reboot retention, Ethernet
   unplug/reconnect and continued serial and lamp response. With lamp supply
   intact remove board power and verify red. With all power removed expect dark.
   Record results, queue drops and error counts. Restore approved settings.

## Milestone 2 simultaneous alarms

Use the new [bench configuration](bench.json) at http://10.68.10.200/ on an
isolated network and explicitly confirm only for testing. The example requires
coolant and running-only oil pressure from the selected ECU. **These are invented
test limits with no approval for engine service.** Use the manual commands
below or run the automatic scenario. Hold each input at least four seconds.
Each sensor profile keeps RPM at 1800 and returns unspecified inputs to the
simulator defaults. Enter 1800 between tests to verify recovery.

| Command | Expected indications |
|---|---|
| hot | Coolant 95 °C, high caution, red |
| low-oil | Oil 120 kPa, low warning, solid red |
| both | Both descriptions visible, overall warning wins |
| no-oil | Oil stale after 2000 ms, communication fault |
| no-coolant | Coolant stale after 3500 ms, communication fault |
| oil-error | Oil error immediately, communication fault |

Restart the simulator with --oil 0. At zero RPM verify that oil shows
running only and stopped RPM drives the warning. At 1800 expect low oil
warning. On the isolated bench, clear Required for coolant while keeping
Monitor enabled. Repeat no-coolant with normal oil pressure. Expect stale
coolant, no coolant alarm and normal overall status. Verify the settings
survive reset and compare a fresh export with the saved configuration.
Restore factory settings or the reviewed installation export before service.
