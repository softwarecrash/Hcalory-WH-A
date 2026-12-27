# MQTT and Home Assistant

For a complete topic map and ioBroker setup instructions, see [ioBroker: datapoints and controls](ioBroker.md). Command-only topics do not appear from an MQTT subscription alone; that guide explains how to create the five writable states.

## Setup and output format

Open Settings > MQTT, enter the TCP broker (normally port 1883), credentials if needed and a unique topic prefix. Default prefix: `hcalory-wh-a`. A blank host disables MQTT. Transport is TCP without TLS.

- **Publish status as JSON instead of individual topics unchecked:** individual retained values under `<prefix>/status/<field>`.
- **Checked:** the same useful values in one retained JSON at `<prefix>/status`.

Save and restart applies the choice. Only one telemetry format is published. Stored format settings are respected. On reconnect the bridge removes obsolete retained diagnostics and the old output format under its own status subtree. Give every bridge its own prefix.

## Simple controls

Send non-retained messages to these topics. No command object, ID, first/second value or acknowledgement flag is needed.

| Topic | Payload | Meaning |
|---|---|---|
| `<prefix>/control/power` | `true` / `false` | Start / stop |
| `<prefix>/control/mode` | `P1`, `P2`, `P3` | Select program |
| `<prefix>/control/time` | e.g. `30` | P1 runtime, 10?90 minutes, steps of 10 |
| `<prefix>/control/min` | e.g. `50` | Shared P2/P3 minimum, 30?85 C |
| `<prefix>/control/max` | e.g. `80` | P1 maximum or shared P2/P3 maximum, depending on active program |

Power booleans are literal lowercase `true` and `false`, without JSON quotes. Settings/power requests never start automatically at boot or after reconnect. Retained and duplicate-flagged commands are ignored. The normal bus permissions, current-program validation and heater readback still apply. In PASSIVE or while AUTO detects the original controller, transmission is blocked. Internal command progress stays in Web Serial / USB and the web diagnostics; it is not exported as MQTT command objects.

State and command topics are separate to prevent the ESP from interpreting its own readback as a new command. In Home Assistant they appear as one power switch and program/time/minimum/maximum controls.

## Published values

The telemetry schema is deliberately limited to user-facing values:

| Field | Meaning |
|---|---|
| `heater_connected` | Fresh heater communication |
| `power` | Observed on/off state. Starting counts as on and confirmed cooldown counts as off. |
| `mode` | P1 / P2 / P3 |
| `heating_time_minutes` | P1 runtime setting |
| `min_temperature_c` | Shared P2/P3 minimum; null in P1 |
| `max_temperature_c` | Maximum for the active program |
| `supply_voltage_v` | Heater supply voltage |
| `exhaust_temperature_c` | Provisional exhaust temperature curve |
| `internal_1_temperature_c` | Heater water temperature shown by the original controller (byte 7 minus 50) |
| `internal_2_temperature_c` | Provisional internal Celsius estimate (byte 12 minus 50) |
| `flow_temperature_c`, `return_temperature_c` | Independent external DS18B20 readings rounded to one decimal place |
| `heater_state` | Textual operating state |
| `fault` | E-code, `None` when no known active fault, or null when unknown |
| `tank_level_percent`, `tank_distance_cm`, `tank_volume_l` | Optional tank measurements |

For example, `<prefix>/status/power` carries `true`, `false` or `null`; `<prefix>/status/max_temperature_c` carries the active maximum. The JSON option uses these same fields and no additional diagnostics.

Unknown/stale values are `null`, never an invented zero/off. Power is false for observed idle/cooldown/priming/known faults, true for the observed starting state (or a decoded running flag), and null for unreachable or unmapped states. On does not prove successful combustion. The physical location of Internal 2 and the factory exhaust conversion remain unconfirmed.

RX/TX/NSLP pins, bus counters, individual raw-byte fields, actuator placeholders, internal IDs and power/settings command structures are not published. They remain available through the web/USB diagnostics. Actuator telemetry can be added after a verified mapping exists.

Changes are sampled at most once per second; unchanged values refresh at the configured heartbeat (default 30 seconds). Scalar publications drain in small batches to leave room for heater handling and commands. The retained bridge availability topic `<prefix>/availability` uses `online` / `offline` (Last Will, 15-second keepalive).

The retained topic `<prefix>/ip` holds the bridge IP address as a plain string. It is published on broker connection and when the address changes, independently of the telemetry format. Use availability to check whether the device is online.

## Home Assistant

Enable discovery and configure HA's MQTT integration to use the same broker. Discovery works with either output format and preserves the remaining entity IDs when switching. It provides tank sensors, voltage, provisional temperatures, heater state/fault, a program select, runtime/minimum/maximum numbers and **one power switch**.

The former start/stop buttons, separate P1 maximum entity and raw-byte diagnostic entities are removed from retained discovery configuration. Maximum now follows the active program. P2 and P3 share limits. Program-specific controls follow actual readback, not optimistic local values.

When discovery is enabled, `<prefix>/availability/<entity>` provides the required per-entity online/offline state. These are HA availability signals, not extra commands or measurements. They are removed when discovery is disabled. A disconnected heater does not hide valid tank measurements.

Advanced integrations may continue to send the existing JSON command format to `<prefix>/set`; legacy start/stop/P1-max control topics remain accepted for compatibility. No request IDs or JSON command-result datapoints are published. Use the simple controls above for normal operation.

## One raw telegram datapoint

`<prefix>/raw` contains one complete checksum-valid heater reply as an uppercase hex line, e.g. `EA C0 ... EB` (all 20 bytes, separated by spaces). It is published for every received reply while MQTT is connected, including identical repetitions and currently unmapped reply types. There is no separate byte breakdown and no HA diagnostic entity.

This single retained datapoint is available independently of the parsed-status JSON/individual-topic setting. It retains the last received reply when the heater stops communicating; `status/heater_connected` (or its JSON field) indicates freshness. It is an RX reply stream, not transmitted requests or unframed UART noise. A logger can subscribe to this one topic. MQTT delivery uses QoS 1, so a logger must tolerate possible transport retransmissions.

Capture uses a 16-frame FIFO and drains at most four frames per main-loop pass, without blocking heater polling. Offline frames are not replayed. Backpressure overflow discards oldest pending raw frames and reports the count in Web Serial / USB; this is a live diagnostic stream, not an offline recorder.
