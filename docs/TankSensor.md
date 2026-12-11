# HC-SR04 tank sensor

## Wiring and defaults

| Target | TRIG | ECHO |
|---|---:|---:|
| ESP32-C3 SuperMini | GPIO6 | GPIO7 |
| Wemos D1 Mini32 | GPIO25 | GPIO26 |

Defaults come from PIN_TANK_TRIG_DEFAULT and PIN_TANK_ECHO_DEFAULT in platformio.ini. The sensor is disabled by default; enabling it and pin changes are persisted in the tank settings namespace. Saved values override build defaults.

For the common 5 V HC-SR04, connect VCC to 5 V and share GND with the ESP32. TRIG connects to the configured output GPIO. ECHO must be reduced to the ESP32's 3.3 V level before the input GPIO: for example ECHO -> 4.7 kohm -> GPIO node -> 9.4 kohm (two 4.7 kohm resistors in series) -> GND, or a suitable level shifter. With a 5 V ECHO this divider gives about 3.33 V. Verify the actual module variant: 3.3 V HC-SR04 variants also exist. Do not feed a 5 V ECHO directly into an ESP32.

The sensor faces downward at the liquid surface. Percentage is linear in measured height; optional litres assume a uniform tank cross-section. Sloped, horizontal round or irregular tanks require a separate volume mapping for accurate litres. No fuel/thermal control decisions use this sensor.

Source: [HC-SR04 datasheet](https://cdn.sparkfun.com/datasheets/Sensors/Proximity/HCSR04.pdf), 2-400 cm nominal distance range, 10 us trigger and pulse microseconds / 58 for centimetres. Actual tank geometry, reflections and module variant require a hardware check.

## Setup

Open Settings > Device Settings > Tank sensor (HC-SR04).

- Enable the sensor and select TRIG/ECHO GPIOs.
- Distance at 0% is the sensor-to-surface distance when empty (default 40 cm).
- Distance at 100% is the smaller sensor-to-surface distance when full (default 5 cm).
- Empty must exceed full by at least 0.5 cm; both endpoints must lie in 2-400 cm.
- Optional capacity accepts 0-10000 litres; 0 hides the volume estimate.
- Live distance, percentage and volume are displayed below the form. Buttons copy the current valid distance into either calibration field; this does not save until Save and restart is pressed.
- Save and restart applies all settings. Unsaved fields are preserved during live updates.

Formula: percent = clamp(100 * (empty_cm - distance_cm) / (empty_cm - full_cm), 0, 100). A valid distance beyond either calibration endpoint saturates at 0/100; a missing echo is never interpreted as an empty or full tank.

GPIOs reserved by heater RX/TX/NSLP, the configured temperature bus/LED, USB, boot or flash are rejected. The heater configuration also rejects GPIOs reserved by an enabled tank sensor. Invalid restored configuration disables only tank measurement and reports a configuration error; it never reassigns heater GPIOs.

## Measurement and failures

One measurement per second. Only the 10 us trigger is generated synchronously; rising/falling ECHO edges are captured by an interrupt. No pulseIn or millisecond echo wait blocks the heater loop. An echo has 30 ms to arrive. Pulse duration is converted using /58, then checked against 2-400 cm. The latest five valid distances are median filtered (during startup, only available samples are used).

A single bad measurement retains the previous value with a diagnostic. Three consecutive failures clear the value/filter; readings expire after five seconds even without further processing. Failed measurements never generate artificial 0/100% values. A subsequent valid measurement restores availability. Status reasons: disabled, invalid_calibration, pin_conflict, waiting_for_echo, ok, no_echo, out_of_range, echo_stuck_high.

## HTTP / MQTT / Home Assistant

GET /api/tank/config returns saved settings, available pins, defaults and runtime readings. POST accepts URL-encoded enabled (0/1), trig, echo, empty_cm, full_cm and capacity_l, validates, saves and schedules a restart. Existing web authentication and setup-AP restrictions apply.

GET /api/status and MQTT <prefix>/status include:

- tank_enabled: requested sensor enable setting
- tank_available: valid fresh reading, independent of heater connectivity
- tank_status: diagnostic string
- tank_distance_cm: filtered distance, one decimal or null
- tank_level_percent: calculated percentage, one decimal or null
- tank_volume_l: estimate, two decimals or null (also null when capacity is 0)

HA discovery adds Tank level (%), Tank distance (cm) and Tank contents (estimated, L). Their availability uses the bridge's MQTT Last Will plus tank_available, not heater_connected. Volume additionally requires a non-null volume estimate. Thus heater faults or disconnected heater communications do not hide valid tank readings. The existing discovery-disable cleanup includes these three sensor configs.

## Checks

Native tests cover calibration endpoints, midpoint, clamping, invalid/nonfinite calibration, median spike rejection, timeout/failure clearing, freshness including millis wraparound, and board GPIO conflicts. Web tests cover setup, calibration capture, unsaved edits, save validation and tank display independent of heater status. GPIO timing, echoes, tank reflections and the divider still need testing on the connected hardware.

## Personal calibration note from the user's Tasmota setup

The supplied Rule3 uses SCALE1 with input endpoints 48 and 4 and output endpoints 0 and 100: this user's empty distance is 48 cm (0%), full distance is 4 cm (100%). The rule explicitly limits readings below 4 cm to 4 cm before scaling. This is a personal reference only, not a firmware default or an automatically applied setting. Firmware defaults remain 40 cm empty / 5 cm full; saved user settings remain independent.
