# HTTP and persistence, schema 2

Trusted isolated Ethernet only. No TLS or user accounts. HTTP GET serves /,
/config and /diagnostics from one embedded HTML file. GET /api/status returns
a JSON object. All times are monotonic milliseconds since boot, ages in ms.
Flags are integer 0 or 1. Names match [the runtime](../main/network.cpp).

- ms, health (UNCONFIGURED, INITIALIZING, NORMAL, CAUTION, WARNING,
  COMMUNICATION_FAULT, INTERNAL_FAULT), engine (UNKNOWN, STOPPED, STARTING,
  RUNNING), green and red lamp commands, maintenance (BUT1 held), testing,
  saved (valid NVS object loaded or committed), active kbps (0 on CAN failure),
  source (decimal) and fps (frames per second).
- signals is an array of name, unit, spn, quality, value, raw, ms, validAgeMs
  and hz (integer rate from the last approximately one-second window).
  Each signal also reports monitor, required, alarm and reason. Alarm uses
  health labels. NORMAL with a reason such as display only or running only
  means there is no active fault from that signal. Always check quality and
  overall health before interpreting it. Activation pending can produce
  INITIALIZING during first acquisition. The monitor publishes readings and
  decisions together at 50 Hz.
  Quality is never, valid, reserved, error, unavailable, malformed or stale.
  Missing times are -1. Only valid samples have a non-null engineering value.
  Raw counts are null for never or malformed. Stale raw counts are historical.
- GET /api/diagnostics adds board, version, git, idf, reset (esp_reset_reason_t),
  heap bytes, schema, radioPolicy, link, ip, listenOnly, controller
  (twai_error_state_t or -1 before sampling), errors (bus errors), dropped
  (ISR receive or queue failures), total, extended, standard, supported and
  unsupported (other extended frames). last and eec1 contain id, ms, dlc,
  extended, remote and hex. Ignore empty frames. observed holds the first
  32 distinct [PGN, source, count] triples. events holds the last 12
  [ms, health] transitions newest first. Changing source clears bus history.
  Export via the Diagnostics link. Poll moderately, ideally one client.
- GET /api/config returns the saved or default object. POST /api/config
  replaces it. Use Content-Type application/json exactly and a complete
  object under 3900 bytes with unique literal keys. Scalar fields are unsigned
  decimal integers. The rules array also accepts null and signed decimal limits.
  See [factory defaults](factory.json) and [unconfirmed bench example](bench.json).
  Hold BUT1 through the request. Success returns `{"ok":true}`. Handle 400 for
  invalid settings, 403 for maintenance required and 500 for storage failure or
  button release during commit. POST /api/test takes `{}` with the same guard.
  There are no transmit, firmware upload or command endpoints.

| Fields | Accepted values |
|---|---|
| schema, confirmed | 2, explicit flag |
| source, kbps | 0–253, 250 or 500 |
| lowWarning, lowCaution, highCaution, highWarning | strictly increasing positive RPM up to 8031, all zero allowed only unconfirmed |
| hysteresis | 0–4000 RPM, less than half caution span |
| runningRpm | 1–8031, at most lowCaution when range defined |
| activateMs, recoverMs | 0–10000, 0–30000 |
| timeoutMs, graceMs | 100–30000, 0–60000 |
| stoppedWarning, flash, dhcp | flags |
| ipLast | 1–254 on 10.68.10.0/24 (default 200), no static gateway or DNS |

## Signal rules

GET /api/parameters returns one object per additional signal in registry order
with spn, name, unit, min, max and default timeoutMs. The rules field contains
exactly 14 arrays in that order. The device validates the SPN at each position.
Compact rows fit a single NVS string. For example, the **bench-only** oil row
is `[100,1,1,1,150,220,null,null,10,300,1000,2000,3,3]`.

| Index | Value |
|---|---|
| 0 | SPN |
| 1, 2, 3 | Monitoring enabled, required, running only (0 or 1 each) |
| 4–7 | Low warning, low caution, high caution, high warning. Use null for each disabled boundary. |
| 8 | Nonnegative hysteresis in the signal's canonical units |
| 9, 10 | Activation 0–10000 and recovery 0–30000 ms |
| 11 | Timeout 100–60000 ms |
| 12, 13 | Timeout and invalid severity. 1 caution, 2 warning, 3 communication fault. |

Limits and hysteresis accept up to five fractional digits without exponents.
Enabled boundaries must increase within the published signal range, leave
space to recover and separate opposite sides by more than twice hysteresis.
Required implies enabled. A required row may check freshness alone. Other
enabled rows need at least one boundary. Running-only suspends all checks
for that row whenever RPM does not indicate RUNNING. Timers reset on suspension,
invalidity or configuration replacement. Disabled rows still report age and quality.
Never received and stale select timeout severity. Reserved, unavailable, error
and malformed select invalid severity. Only required rows apply these severities.
Missing or invalid data immediately suspends numeric comparisons. RPM retains
the top-level fields and always uses communication fault for missing or invalid data.

## Persistence

NVS namespace hpu holds one validated JSON string under limits. Only changed
explicit saves write. NVS provides entry CRC and interrupted-write recovery.
There is no application backup slot. After interrupted power verify settings
before service. Invalid or unsupported data falls back to uncommissioned
defaults without erasing the partition. NVS initialization failure latches
internal fault. Valid schema 1 NVS records migrate
in RAM, preserving RPM settings and disabling additional alarms. The dashboard
also converts legacy files on import. Only schema 2 is accepted over POST to
prevent stale clients erasing new rules. See [provisioning](PROVISIONING.md)
for address migration and rollback.
