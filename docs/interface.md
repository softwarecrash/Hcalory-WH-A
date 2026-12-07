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

Mode is P1, P2, P3 or null. Both P3 fields are null outside P3. A fault object has a raw string code and an English message. For an unmapped code, the message is null. For an explicitly fault-free state, use a fault object with both fields null.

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
