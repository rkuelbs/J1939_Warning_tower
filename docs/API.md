# HTTP and persistence, schema 1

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
  replaces it. Use Content-Type application/json exactly and a complete flat
  object under 512 bytes with unique, literal keys and unsigned decimal integers.
  See [factory defaults](factory.json) and [unconfirmed bench example](bench.json).
  Hold BUT1 through the request. Success returns `{"ok":true}`. Handle 400 for
  invalid settings, 403 for maintenance required and 500 for storage failure or
  button release during commit. POST /api/test takes `{}` with the same guard.
  There are no transmit, firmware upload or command endpoints.

| Fields | Accepted values |
|---|---|
| schema, confirmed | 1, explicit flag |
| source, kbps | 0–253, 250 or 500 |
| lowWarning, lowCaution, highCaution, highWarning | strictly increasing positive RPM up to 8031, all zero allowed only unconfirmed |
| hysteresis | 0–4000 RPM, less than half caution span |
| runningRpm | 1–8031, at most lowCaution when range defined |
| activateMs, recoverMs | 0–10000, 0–30000 |
| timeoutMs, graceMs | 100–30000, 0–60000 |
| stoppedWarning, flash, dhcp | flags |
| ipLast | 1–254 on 192.168.10.0/24, no static gateway or DNS |

NVS namespace hpu holds one validated JSON string under limits. Only changed
explicit saves write. NVS provides entry CRC and interrupted-write recovery.
There is no application backup slot. After interrupted power verify settings
before service. Invalid or unsupported data falls back to uncommissioned
defaults without erasing the partition. NVS initialization failure latches
internal fault. Migrate by exporting before upgrade, explicitly translating
to the new schema and revalidating before import. No implicit migration.
