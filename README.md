# Hcalory WH-A

Monitor and control a **Hcalory WH-A diesel water heater** with an ESP32. Use your browser, MQTT / Home Assistant, or an optional local touchscreen.

## Features

- Live heater status, supply voltage and fault codes.
- Start / stop and program selection: P1, P2 and P3.
- Adjustable program time and temperature limits.
- Fuel priming with ON/OFF controls and a two-minute ESP session limit.
- MQTT monitoring and control, with optional Home Assistant discovery.
- Complete received heater telegrams in one MQTT `raw` topic for live logging.
- Optional DS18B20 sensors for external flow and return temperatures.
- Optional HC-SR04 tank level sensor with empty/full calibration and estimated litres.
- Optional 4-inch Hosyond touchscreen for local monitoring and control.
- Wi-Fi setup, device settings, live logs and firmware updates through the web interface.
- Configuration backup and restore.

**Compatibility:** Developed for the Hcalory WH-A and its yellow communication wire. Other heaters are not confirmed compatible. The TJA1020 provides the electrical interface; the observed telegrams use proprietary 9600-baud UART communication rather than standard LIN frames.

## Parts required

- A supported ESP32 board.
- TJA1020 transceiver or suitable module.
- Suitable ESP32 power supply: USB for setup, or a suitable regulated supply for installation.
- Wiring, pull-ups and any level adaptation required by your module.
- Optional: two DS18B20 sensors and a shared data-line pull-up.
- Optional: HC-SR04 with ECHO level adaptation.

**Do not connect the yellow wire directly to an ESP32 GPIO.** It has a 12 V idle level. Check the transceiver module's RXD output and pull-ups: ESP32 GPIOs require 3.3 V levels. Share ground between heater, transceiver and ESP32. The blue wire is not used.

Follow the [TJA1020 wiring guide](docs/communication/TJA1020.md). Module header positions and onboard resistors vary; use the signal labels.

## Choose your board

| Board | PlatformIO environment | Local display |
|---|---|---|
| Wemos D1 Mini32 / matching classic ESP32 wiring | `wemos_d1_mini32` | No |
| ESP32-C3 SuperMini, 4 MB | `esp32_c3_supermini` | No |
| Hosyond 4-inch ESP32-32E, ST7796S + XPT2046 / E32R40T | `hosyond_4` | Yes |
| Same Hosyond board without display support | `hosyond_4_headless` | No |

Only `hosyond_4` includes the display library, fonts and touch interface. Physical display and touch verification is still pending. See [display setup](docs/HosyondDisplay.md).

On the touchscreen, tap the Wi-Fi symbol on the main screen to scan networks, select an SSID and enter its password using the on-screen keyboard. New primary credentials are saved only after a successful connection; a failed attempt keeps the previous settings. This trial interface supports visible networks and printable ASCII passwords.

When the heater is off or unreachable, the screen backlight turns off after 60 seconds without touch. Touch once to wake it without pressing a control. Active heater states keep the display on and wake it automatically.

The rear RGB LED indicates status: red = heater fault, blinking red = heater unreachable, blue = Wi-Fi disconnected, yellow = configured MQTT disconnected, magenta = heater active, green = idle. Fault / connection warnings take priority. An unconfigured MQTT broker causes no warning. The LED turns off with the screen.

### Default external pins

| Connection | Wemos D1 Mini32 | ESP32-C3 SuperMini | Hosyond, both variants |
|---|---:|---:|---:|
| ESP RX, from TJA RXD | 16 | 4 | 32 |
| ESP TX, to TJA TXD | 17 | 5 | 25 |
| TJA NSLP / SLP enable | 22 | External enable | External enable |
| DS18B20 data bus | 21 | 3 | 23 |
| HC-SR04 TRIG | 25 | 6 | 18 |
| HC-SR04 ECHO, after level adaptation | 26 | 7 | 19 |

Numbers are **GPIO numbers**, not connector positions. External enable means `NSLP = -1` in firmware and a correctly wired enable signal outside the ESP's control. Check your module's requirements in the wiring guide.

Defaults are in [platformio.ini](platformio.ini). Heater and tank pins can also be changed under **Settings > Device Settings**. Saved settings override build defaults, including after updates. Check assignments before restoring a configuration onto another board.

## Getting started

1. Build and flash the firmware for your board, as described below.
2. Connect to **Hcalory-WH-A-AP**. On a fresh configuration this Wi-Fi network is open.
3. Open **http://192.168.4.1** if the setup page does not open automatically.
4. Select your Wi-Fi network, enter the password below it and save.
5. Reconnect your phone or computer to your normal network. Open **http://hcalory-wh-a.local**, or use the ESP's IP address from your router / USB log.
6. Under **Settings > Device Settings**, check the heater pins and choose the connection mode below.
7. Verify live heater status before using controls. Configure MQTT and optional sensors as needed.

If no usable saved Wi-Fi connection is available, the ESP opens its setup AP. In that AP, only network setup is available. Connect the ESP to your normal network for the full interface. Network settings also support a fallback network, static IP, AP password and web login.

### With or without the original controller

| Setup | Mode | Behaviour |
|---|---|---|
| Original controller connected; monitoring only | **PASSIVE** | Listens without sending |
| ESP replaces the original controller | **POLL** | Requests status and allows ESP control |
| Automatic detection | **AUTO**, default | Listens first and yields while a controller is detected |

For ESP control, disconnect the original controller and use **POLL**. AUTO uses timing heuristics and does not guarantee collision-free operation. Controls are disabled in PASSIVE and while AUTO detects the controller. Without the controller, the bus still needs suitable pull-up / termination; software cannot supply it.

## Heater operation

Choose the program on the dashboard and use the edit buttons:

| Program | Adjustable settings |
|---|---|
| P1 — Normal | Runtime: 10–90 minutes in 10-minute steps; maximum temperature |
| P2 — Cycle | Minimum and maximum temperature |
| P3 — Constant temperature | Minimum and maximum temperature |

Temperature settings are **30–85 °C**. P2 and P3 share their limits. Changing settings does not start the heater. Controls show heater readback; sending alone does not mean a command was accepted. A start acknowledgement confirms entry into the starting phase, not successful combustion.

### Fuel priming

Open **Settings > Device Settings > Fuel priming** and use ON / OFF. Priming requires fresh idle status and permission for the ESP to transmit. The ESP ends its own session after at most two minutes; this is a firmware limit, not a confirmed heater-side watchdog.

On the touchscreen, priming is under the settings gear. The button shows remaining time. Navigation stays locked until OFF is confirmed; an uncertain stop or lost connection keeps it locked.

### Understanding the readings

Some measurements are still being identified:

- **Heater water temperature:** byte 7 minus 50, matched against the original controller display. **Internal 2:** provisional byte 12 minus 50 estimate.
- **Exhaust temperature:** estimated using an empirical sensor curve, not a verified factory conversion.
- **Blower, dosing pump and water pump telemetry:** unavailable until their fields are identified.
- **Remaining runtime:** unavailable until its field is established.

`Unavailable` / `--` means missing, stale or unmapped data; it does not mean zero. External DS18B20 readings are separate measurements. See [telegram field notes](docs/communication/Telegrammfelder.md).

## MQTT and Home Assistant

1. Open **Settings > MQTT**.
2. Enter the broker host, TCP port (normally `1883`) and credentials if required.
3. Give each bridge a unique topic prefix; default: `hcalory-wh-a`.
4. Enable **Home Assistant discovery** if wanted, then save and restart.
5. Configure Home Assistant's MQTT integration to use the same broker.

Discovery adds sensors, program selection, time / temperature controls and one power switch. It is off by default. A blank broker host disables MQTT. Current transport is TCP without TLS.

Status: individual topics such as `hcalory-wh-a/status/supply_voltage_v` by default. Enable **Publish status as JSON instead of individual topics** under MQTT settings to switch to a single JSON at `hcalory-wh-a/status`. Only the selected format is sent; Home Assistant discovery follows it. JSON commands: `hcalory-wh-a/set`. Send commands **without retain**. Commands are not replayed on reboot or reconnect.

See [MQTT setup and command examples](docs/MQTT.md), including fuel priming through the JSON interface.

## Optional sensors

**Flow and return:** Connect externally powered three-wire DS18B20 sensors to the shared bus with a suitable pull-up. Under Device Settings, assign their detected ROM addresses to Flow and Return. Assignments take effect without restarting. Disconnected probes appear unavailable.

**Tank level:** Enable HC-SR04 under Device Settings > Tank sensor. Set sensor-to-liquid distances for **0% (empty)** and **100% (full)**, then optionally tank capacity. Full distance must be smaller than empty distance. The sensor starts disabled. A common 5 V module needs ECHO level adaptation. Litres assume uniform tank cross-section. See [tank wiring and calibration](docs/TankSensor.md).

## Build and flash

Install [PlatformIO](https://platformio.org/), open the project and select your board's environment. For ESP32-C3 SuperMini:

```sh
pio run -e esp32_c3_supermini
pio run -e esp32_c3_supermini -t upload
```

Replace the environment for other boards. PlatformIO handles the initial USB upload, including bootloader and partition table.

After each successful build, the latest files for that environment/version are copied to the Git-ignored `firmware/` folder:

- `Hcalory-WH-A_<environment>_V<version>.bin`: merged USB/factory image, including bootloader and partitions (flash at address `0x0`; can overwrite saved settings).
- `Hcalory-WH-A_<environment>_V<version>.bin.ota`: application only, for the web updater or GitHub releases. Use this file to update while retaining configuration.

Rebuilding the same environment/version replaces these files. Original build files remain in `.pio/build/<environment>/`.

If the C3 is not detected, hold BOOT, tap RESET and release BOOT, then select the newly enumerated port. USB logs use **115200 baud**.

Web assets are compressed and embedded automatically. No separate filesystem / web-page upload is needed.

### Updates and backups

Use **Settings > Firmware Update** for manual application upload or the GitHub updater. Choose the **same board environment**. Use the exported `.bin.ota` (or `.pio/build/<environment>/firmware.bin`) for manual application updates, not the merged factory image. Firmware and web interface update together.

The updater checks [project releases](https://github.com/softwarecrash/Hcalory-WH-A/releases) for `Hcalory-WH-A_<environment>_V<version>.bin.ota`.

The same page downloads or restores JSON configuration backups. Restore replaces settings and restarts the ESP. Backups contain credentials; keep them private and check GPIO assignments before restoring to another board.

## Troubleshooting

| Symptom | Check |
|---|---|
| Heater offline | Power, common ground, yellow wire, TJA supply / enable, RX/TX assignments and termination |
| Controls disabled | PASSIVE, controller detected in AUTO, stale status, active command or priming |
| No dashboard at 192.168.4.1 | Setup AP serves network setup only; use your normal Wi-Fi after setup |
| No HA entities | Broker connection, matching HA broker, discovery enabled, unique topic prefix and restart |
| Sensor shows -- | Wiring / assignment, tank enable / calibration, stale data or an unmapped field |

**Web Serial** shows live application logs. Use **Copy log** to share a capture and pause autoscroll to inspect it. USB also shows boot and framework messages. For diagnosis, include your board, connection mode, whether the original controller is connected, and a short log with `WH-A DISPLAY`, `WH-A TX` and `WH-A RX` lines.

## Further documentation

- [TJA1020 wiring and connection modes](docs/communication/TJA1020.md)
- [MQTT / Home Assistant](docs/MQTT.md)
- [ioBroker: topic map and writable controls](docs/ioBroker.md)
- [Hosyond touchscreen and calibration](docs/HosyondDisplay.md)
- [HC-SR04 tank sensor](docs/TankSensor.md)
- [Known telegram fields](docs/communication/Telegrammfelder.md)
- [Fuel priming analysis](docs/communication/Auswertung_Fuel_Priming.md)

Network setup and parts of the web / update architecture originate from Solar2MQTT. Its license is included in [licenses/Solar2MQTT.txt](licenses/Solar2MQTT.txt).
