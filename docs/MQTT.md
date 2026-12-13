# MQTT and Home Assistant

## Setup

1. Flash the matching application image; the MQTT page and all web assets are embedded.
2. In Settings > MQTT, enter the broker host, TCP port (normally 1883), optional username/password and topic prefix. Each bridge needs a distinct prefix.
3. Enable Home Assistant discovery if wanted, then Save and restart. Host empty disables MQTT. Password left blank keeps the stored password; Clear saved password removes it. GET /api/mqtt/config never returns the password.
4. Configure Home Assistant's MQTT integration to use the same broker. The bridge publishes discovery under homeassistant/<component>/wha_<mac>/<entity>/config. IDs stay stable across firmware updates and topic-prefix changes.

The transport is asynchronous TCP (espMqttClientAsync 1.7.3); this release does not provide TLS. Legacy SSL=true settings restored from an old backup disable MQTT until saved as TCP in the MQTT page. The page labels the TCP transport. Unreachable brokers/reconnects never run a blocking socket loop on the heater task.

## Topics

Default prefix: hcalory-wh-a. Replace it in all examples if changed.

| Suffix | Direction | Retained | Purpose |
|---|---|---|---|
| /availability | bridge -> broker | yes | online; offline Last Will (15 s keepalive) |
| /status | bridge -> broker | yes | Heater status JSON with actual readback |
| /set | broker -> bridge | NEVER | JSON command |
| /command_result | bridge -> broker | no | queued / awaiting_reply / confirmed / unconfirmed / rejected / superseded / expired_without_sending / write_failed |
| /control/mode | broker -> bridge | NEVER | P1, P2 or P3 |
| /control/time | broker -> bridge | NEVER | Integer minutes, P1 only |
| /control/p1_max | broker -> bridge | NEVER | Integer Celsius, P1 only |
| /control/min | broker -> bridge | NEVER | Integer Celsius, active P2/P3 only |
| /control/max | broker -> bridge | NEVER | Integer Celsius, active P2/P3 only |
| /control/start | broker -> bridge | NEVER | PRESS, explicitly requests start |
| /control/stop | broker -> bridge | NEVER | PRESS, explicitly requests stop |

Status changes are sampled/published at most once per second; unchanged state uses the configured heartbeat (default 30 s). The JSON exposes the same heater fields as HTTP /api/status, including link diagnostics, settings/power results, voltage, raw exhaust byte and the provisional exhaust curve. HTTP adds network fields. Legacy jsonMode and triggerTopic do not select alternate protocols; publication is always structured JSON.

## JSON commands

Send non-retained messages to <prefix>/set. Optional request_id is echoed in command_result (string, at most 64 characters). Acceptance means queued, not physically applied. Terminal confirmation requires heater readback. The assigned id is scoped by kind (power/settings).

```json
{"request_id":"program-1","action":"set_mode","mode":"P1"}
{"request_id":"time-1","action":"set_heating_time","heating_time_minutes":30}
{"request_id":"p1-temp","action":"set_p1_max","max_temperature_c":80}
{"request_id":"limits-1","action":"set_settings","mode":"P2","min_temperature_c":50,"max_temperature_c":70}
{"request_id":"program-3","action":"set_mode","mode":"P3"}
{"action":"set_min_temperature","min_temperature_c":55}
{"action":"set_max_temperature","max_temperature_c":75}
{"action":"set_settings","mode":"P1","heating_time_minutes":40,"max_temperature_c":80}
{"request_id":"start-1","action":"set_power","power":"on","confirmed":true}
{"request_id":"stop-1","action":"set_power","power":"off"}
```

set_mode uses the selected program's pair already read from the heater. Single-field edits preserve the companion value and target the active program. P2/P3 share limits. Explicit set_settings carries a complete pair. P1 time: 10-90 minutes, steps of 10. Temperature settings: integer 30-85 C according to manual section 11.6, minimum <= maximum. This applies to P1 maximum and both shared P2/P3 limits, including Home Assistant number entities. HTTP and MQTT share validation and the same adapter queue/arbitration/readback.

Retained and MQTT duplicate-flagged commands are ignored. Incoming payload is bounded to 512 bytes and queued across callbacks; queued commands older than five seconds or from an earlier connection are rejected. MQTT clean sessions prevent offline broker command backlogs. No control is replayed at boot or broker reconnect. Start requires confirmed=true and a fresh idle response; a HA start button press is an explicit confirmed command. Stop remains available when data is stale, takes priority and cancels pending settings. Sending is rejected in PASSIVE and in AUTO while an original display is detected. No automatic retries of heater writes.

## Home Assistant entities

- Three tank sensors: level, distance and estimated contents.
- Six sensors: voltage, provisional exhaust temperature, byte-7 and byte-12 Fahrenheit hypotheses, heater state and fault code.
- Six diagnostic raw-byte sensors: bytes 2, 3, 11, 13, 15 and 17 (zero-based). Byte 3 is the status/error byte; the other assignments remain open. No RPM, percentage, pump rate or actuator state is inferred from them.
- Program select: P1/P2/P3.
- Four numbers: P1 heating time, P1 maximum, shared P2/P3 minimum and maximum. Inactive-program controls are unavailable. Numbers/select show readback, not optimistic local settings.
- Start and stop buttons. Start availability follows fresh idle state; stop follows adapter sending availability.

Availability combines the bridge Last Will topic and status-derived heater/control availability. Experimental temperatures stay explicitly named experimental. No inferred temperature is used for automatic regulation. Program and settings controls are unavailable while another command is pending. Rejected/unconfirmed requests are reported on command_result; in HA the actual state remains unchanged.

Status also contains `actuators.blower` (running/rpm/percent), `actuators.dosing_pump` (running/hz/percent), and `actuators.circulation_pump` (running). Each currently has `mapping: "unassigned"` and null readings. Unknown state is never emitted as false or zero. `raw_telemetry.bytes` contains the complete 20-byte current response; `observed_fields` contains decimal/8-bit representations and `words` contains both endian interpretations of byte pairs 13/14 and 14/15. `raw_byte_2`, `raw_byte_3`, `raw_byte_11`, `raw_byte_13`, `raw_byte_15`, and `raw_byte_17` are the flat diagnostic fields used by HA. All current raw fields become null when heater data is stale. The last received frame remains in heater_link with its age for diagnosis.

Raw telemetry participates in MQTT change detection, so an otherwise unknown byte changing also triggers the next status publication. These are read-only observations, not additional commands. Serial/WebSerial continues to log complete RX frames for later correlation.

Discovery is republished after broker reconnect and Home Assistant's homeassistant/status online birth. Disabling discovery sends retained empty configs for every known entity on the next broker connection, including after saving while the broker was offline. Topic-prefix edits update the same discovery IDs; normal MQTT topics keep working with discovery off. Cleanup cannot contact a previously configured broker after its address/credentials are replaced.

## Validation and hardware check

Desktop tests cover the shared command dispatcher, full-pair preservation, validation, retained/duplicate command rejection, discovery payloads/IDs and settings form password handling. Both ESP targets must build. Broker/HA end-to-end testing still requires the flashed device and a configured broker.

After flashing, configure MQTT and enable discovery. Check the bridge device in HA, change P1 time, select P2, edit shared limits and select P3. Compare returned values with the web interface and WH-A RX frames. Check loss/recovery of heater and broker, retained-command rejection and discovery removal. Test start only when intentional; no start is sent by the build/tests.

Sources: [HA MQTT discovery](https://www.home-assistant.io/integrations/mqtt/), [MQTT numbers](https://www.home-assistant.io/integrations/number.mqtt/), [MQTT select](https://www.home-assistant.io/integrations/select.mqtt/), [MQTT buttons](https://www.home-assistant.io/integrations/button.mqtt/).

## Tank sensor extension

HC-SR04 tank fields are included in /status. Discovery additionally exposes Tank level (%), Tank distance (cm), and optional estimated Tank contents (L), using tank availability independently of the heater. See [Tank sensor configuration](TankSensor.md). There are now 16 discovery entities in total. No MQTT tank calibration commands are implemented; calibration and GPIO changes use Device Settings and a saved restart.

## Fuel priming service command

The shared command dispatcher also accepts `{"action":"set_priming","power":"on"}` or `power:"off"` on the JSON command topic. These are service commands, not retained settings. `fuel_priming` is the observed state (null when stale); `can_priming_on`, `can_priming_off` and `priming_command` expose permissions, result, session ownership, possible-active uncertainty, reason and remaining seconds. ON refreshes D1 every second, with a 120-second software limit and D0 shutdown on errors. No session is persisted or replayed. Device Settings and LCD Settings offer controls; no new HA control entity is added. See communication/Auswertung_Fuel_Priming.md.
