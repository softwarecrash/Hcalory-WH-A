# Web and MQTT interface draft

## Dashboard

Show the current heater temperature, operating mode, flow temperature, return temperature and fault status. Show the configured minimum and maximum temperatures only in P3. Keep the heater temperature distinct from the supplemental DS18B20 readings. The source of the heater reading needs confirmation on the device.

Use English throughout. Show a confirmed fault as English text with the original code. Show an unmapped code as “Unknown fault (code)” and show “No active fault” only when the heater explicitly reports a fault-free state.

## Shared status

Serve the same JSON via GET /api/status and MQTT. Temperatures are numeric in Celsius. Unknown or stale readings are null. Clear heater-derived values when communication is lost. Flow and return are independent of heater link status.

```json
{
  "heater_connected": false,
  "current_temperature_c": null,
  "mode": null,
  "p3_min_temperature_c": null,
  "p3_max_temperature_c": null,
  "flow_temperature_c": null,
  "return_temperature_c": null,
  "fault": null
}
```

Mode is P1, P2, P3 or null. Compatibility P3 fields are populated in P2 and P3, and null outside those modes. A fault object has a raw string code and an English message. For an unmapped code, the message is null. For an explicitly fault-free state, use a fault object with both fields null.

The TJA1020 adapter implements the HTTP status API; see [actual fields and wiring](communication/TJA1020.md). MQTT publication, discovery and control are now implemented; see [MQTT reference](MQTT.md). Earlier proposed action names below are superseded by that reference.

## MQTT

Default topic prefix is hcalory-wh-a. Set a distinct prefix for each device when connecting multiple units.

| Suffix | Direction | Payload |
| --- | --- | --- |
| /availability | ESP32 to broker | Retained online or offline, with offline as Last Will |
| /status | ESP32 to broker | Retained shared status JSON |
| /set | Broker to ESP32 | Non-retained JSON control request |
| /command_result | ESP32 to broker | Non-retained JSON with request_id and outcome |

A request carries request_id and action. Proposed actions are set_power, set_mode and set_p3_limits. Their availability and parameter limits depend on the verified heater protocol. Validate inputs and reject requests while the heater is unavailable. Publish measured or confirmed state on /status and report rejected or unconfirmed requests on /command_result. Require non-retained commands and ignore retained replays when the MQTT client exposes that flag.

## Home Assistant discovery

Add a persisted **Home Assistant discovery** switch to MQTT settings, off by default. When enabled, publish retained discovery configs with stable unique IDs and the ESP32 availability topic. Advertise sensors first and add control entities as actions become supported. When disabled, clear this device's published discovery configs with empty retained payloads, including after reconnect if the broker was offline when the setting changed. Normal MQTT status and control stay available in either setting.

See the [Home Assistant MQTT documentation](https://www.home-assistant.io/integrations/mqtt/) for discovery and availability behavior.

## Web controls and absolute temperatures

P1 (Normal) shows configured heating time when available as heating_time_minutes. P2 (Cycle) shows its mode and live readings. Add cycle-specific fields once their meaning and availability are confirmed. P3 (Constant temperature) shows the lower and upper setpoints and allows direct entry or adjustment with plus and minus.

The web form requires explicit confirmation before sending a working mode change. Its proposed endpoint is POST /api/commands, using the same JSON as the MQTT /set topic. Trusted MQTT clients send a mode change explicitly using the set_mode action and confirmed set to true.

Both interfaces accept absolute Celsius setpoints as a pair, for example:

```json
{"request_id":"example-1","action":"set_p3_limits","min_temperature_c":35,"max_temperature_c":50}
```

The device adapter will use a direct write if supported, or translate the target values into steps with readback once the protocol is known. Validate the range and granularity against the confirmed device capabilities and reject limits outside P3. Report the resulting state only after readback. The local demo updates sample data and never sends heater commands.

### Heating time and power

P1 accepts an absolute heating time from 10 to 90 minutes in steps of 10. The web control uses a pencil beside Heating time. Proposed MQTT and web command: set_heating_time with heating_time_minutes.

Use heater_running and remaining_seconds in shared status. The local demo counts down from its start time in P1 and stops at zero. Editing the configured duration applies to the next start. On hardware, countdown and stop behavior will follow confirmed heater state and protocol.

The Web UI requires explicit confirmation before starting the heater. Stop is immediate. The proposed set_power action accepts power on or off. Require confirmed to be true for on.

## Power control implementation

POST /api/commands now implements set_power with JSON power on/off; on additionally requires confirmed=true. HTTP 202 acknowledges queueing only. The existing start confirmation dialog is wired to it. GET /api/status includes can_start, can_stop, control_reason and power_command (numeric id, power, result). Request IDs are assigned by the ESP; client-supplied request_id is not implemented. See communication/TJA1020.md for bus ownership, timeout and acknowledgement rules. Other proposed actions and MQTT remain pending.

## Program and settings control implementation

POST /api/commands implements set_settings with mode P1/P2/P3 and a complete settings pair. P1 uses heating_time_minutes (10-90, multiples of 10) and max_temperature_c. P2/P3 use min_temperature_c and max_temperature_c; they share limits. Web/API temperature inputs currently accept integers 0-100 C; this is the application's input boundary, not a verified heater capability range. Device acceptance must be checked through readback.

Examples:
```json
{"action":"set_settings","mode":"P1","heating_time_minutes":40,"max_temperature_c":80}
{"action":"set_settings","mode":"P2","min_temperature_c":50,"max_temperature_c":70}
```

The adapter sends the recorded 20-byte FA B0 packet with program at byte 3, first/second parameter at bytes 4/5, constant 05 at byte 6, XOR at 18 and FB at 19. Unchanged settings come from actual heater status. There is one pending settings command, no automatic retries, a 3 s unsent expiry and 700 ms response window. The status exposes can_settings and settings_command {id, result, program, first, second}. Queued HTTP acceptance is not device confirmation: matching EA B0 or C0 mode and values confirms. Mismatched and late replies cannot confirm the command; actual received status still updates normally. Start waits for pending settings; stop can cancel settings and takes priority. AUTO with an active display and PASSIVE disable writing. No settings or power commands are sent merely by loading a page or booting.

The existing mode confirmation dialog sends settings for the selected program using that program's stored pair. P1 offers time and maximum; P2/P3 offer their shared minimum/maximum. Inputs report validation and command errors and display actual readback rather than an optimistic edited state. MQTT settings writes are not implemented.

## MQTT implementation

See [MQTT setup, discovery and command reference](MQTT.md). HTTP and MQTT now share executeHeaterCommand and the same physical adapter. HA exposes select/number/button controls with readback-based state.

## Flash budget preference

User decision: keep HTTPS/GitHub OTA for now, but it may be removed later if flash space becomes tight. This is a fallback option, not an instruction to remove it now. Keep manual firmware upload via the web interface as the intended alternative. TLS/HTTP dependencies are shared; determine actual savings with a before/after build rather than summing library totals.
