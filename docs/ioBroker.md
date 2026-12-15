# MQTT in ioBroker: datapoints and controls

All examples use the topic prefix `hcalory-wh-a`. Replace it if another prefix is configured on the ESP. Your ioBroker adapter instance number may also differ.

## Why is the control folder missing?

The ESP publishes measurements but subscribes to commands. It does not publish values on `control/...`. An ioBroker adapter that creates objects from received messages therefore cannot automatically discover these command-only inputs. An MQTT subscription does not register a folder.

The command inputs still exist. The former `power_command/id`, `settings_command/first` and similar fields were internal status reports, not writable controls. Those reports have been removed.

Create the five command states once in ioBroker and configure them for publishing. **Do not send initial values as commands, and disable retain.**

## Topic overview

| MQTT topic | Direction | Contents |
|---|---|---|
| `hcalory-wh-a/availability` | ESP to ioBroker | Bridge `online` / `offline` |
| `hcalory-wh-a/status/...` | ESP to ioBroker | Individual readings when the JSON option is off |
| `hcalory-wh-a/status` | ESP to ioBroker | Alternative status JSON when the JSON option is on |
| `hcalory-wh-a/control/...` | ioBroker to ESP | The five commands below |
| `hcalory-wh-a/raw` | ESP to ioBroker | Complete received telegram as a hex line |
| `hcalory-wh-a/availability/...` | ESP to Home Assistant | Entity availability, only with discovery enabled |
| `homeassistant/.../config` | ESP to Home Assistant | Automatic HA configuration, not manually entered values |

For individual ioBroker readings, disable **Publish status as JSON instead of individual topics** under **Settings > MQTT** on the ESP, then save. HA discovery is not required for a normal ioBroker MQTT connection.

## The five controls

For every command: **enable Publish, disable Retain, and send only the value without an ioBroker state-object / JSON wrapper.**

| MQTT command topic | ioBroker type | Value to write | Readback |
|---|---|---|---|
| `hcalory-wh-a/control/power` | boolean | `true` to start, `false` to stop | `status/power` |
| `hcalory-wh-a/control/mode` | string | `P1`, `P2` or `P3` | `status/mode` |
| `hcalory-wh-a/control/time` | number | Minutes: 10-90, steps of 10, P1 only | `status/heating_time_minutes` |
| `hcalory-wh-a/control/min` | number | Minimum: 30-85 C, P2/P3 only | `status/min_temperature_c` |
| `hcalory-wh-a/control/max` | number | Maximum: 30-85 C, for the active program | `status/max_temperature_c` |

Readback topics also start with `hcalory-wh-a/`. Minimum must not exceed maximum. P2/P3 share their limits. Minimum is unavailable in P1; maximum then refers to P1.

`true` and `false` are unquoted MQTT payloads. A numeric command contains only a value such as `50`; program selection contains only `P3`. No IDs, `first`/`second` fields or confirmation flags are needed.

A write sends a command. Readback shows whether the heater applied it. Use readback for dashboards rather than the last command value. Check **Web Serial** for rejected commands. Transmission is blocked in PASSIVE and while AUTO detects the original controller. For standalone ESP control, disconnect the original controller and use POLL.

## Adapter `mqtt.0` in client mode

Recent versions provide the **Create topics at start** table in the instance settings. Add the five complete command topics with their types, then restart the instance. This creates writable objects without requiring an incoming message. Older versions may not provide this table.

Disable Retain and **Send state object as mqtt message**. The publish mask must include the command objects. Avoid adding the topic prefix twice or automatically replaying stored command values on connection.

Source: [ioBroker.mqtt: Create topics at start and client settings](https://github.com/ioBroker/ioBroker.mqtt/blob/master/README.md).

## Separate adapter `mqtt-client.0`

1. Add `hcalory-wh-a/#` as an additional subscription to receive status, raw telegrams and availability.
2. Create five states under `0_userdata.0`, for example `Hcalory.control.power`, `.mode`, `.time`, `.min` and `.max`, using the types above.
3. Enable `mqtt-client.0` in their custom settings. Set **topic** to the corresponding full `hcalory-wh-a/control/...` topic. Enable **Publish**, disable **retain** and **as object**; QoS 0 is sufficient. Command states do not need to subscribe to their own topics.
4. Use incoming `status/...` states for readback. Do not publish those readings as commands.

This adapter uses one topic per state for publishing/subscribing, so use separate command and readback states here. Do not control the heater by writing to automatically split status-JSON fields: that adapter feature sends changes using its own `<topic>/set` convention, which does not match the five WH-A inputs above.

Source: [ioBroker.mqtt-client: State Settings and JSON splitting](https://github.com/iobroker-community-adapters/ioBroker.mqtt-client).

## Readings in individual-topic mode

All names below are under `hcalory-wh-a/status/`:

| Name | Type / unit | Meaning |
|---|---|---|
| `heater_connected` | boolean | Fresh heater communication |
| `power` | boolean or `null` | Observed on/off state; starting counts as on |
| `mode` | string | Current program |
| `heating_time_minutes` | number, min | P1 runtime setting |
| `min_temperature_c` | number, C | P2/P3 minimum; `null` in P1 |
| `max_temperature_c` | number, C | Maximum for the active program |
| `supply_voltage_v` | number, V | Supply voltage |
| `exhaust_temperature_c` | number, C | Exhaust temperature from the provisional curve |
| `internal_1_temperature_c` | number, C | Internal temperature 1; assignment provisional |
| `internal_2_temperature_c` | number, C | Internal temperature 2; assignment provisional |
| `flow_temperature_c` | number, C | External flow DS18B20 |
| `return_temperature_c` | number, C | External return DS18B20 |
| `heater_state` | string | Operating state |
| `fault` | string or `null` | Fault code, `None` without a known active fault, otherwise unknown |
| `tank_level_percent` | number, % | Optional tank level |
| `tank_distance_cm` | number, cm | Measured distance to the liquid |
| `tank_volume_l` | number, L | Estimated contents when capacity is configured |

`null` means unknown, unavailable or stale; do not treat it as zero or off. Internal sensor assignment and the factory exhaust conversion remain unconfirmed. Power `true` does not prove successful combustion. JSON mode provides the same fields in `hcalory-wh-a/status`.

## One raw datapoint for logging

Topic: **`hcalory-wh-a/raw`**, type string. Example complete reply:

```text
EA C0 00 F0 02 26 0C 47 28 46 32 00 47 00 07 05 50 00 16 EB
```

Complete valid RX replies are published, including identical repetitions and unmapped reply types. The last value is retained. ESP/controller requests and corrupt UART data are excluded. Individual-byte diagnostics remain in the web/USB logs.

To record identical telegrams, disable changes-only filtering in both the MQTT subscription and your history/logger adapter. Otherwise, ioBroker may store only changed contents despite repeated publications. Subscribe to raw without republishing it. After an interruption the retained value is historical; check availability separately. Offline telegrams are not replayed. See the [MQTT reference](MQTT.md#one-raw-telegram-datapoint) for capture and buffering details.
