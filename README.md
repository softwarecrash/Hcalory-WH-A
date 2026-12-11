# Hcalory WH-A

ESP32 project for monitoring and controlling a Hcalory WH-A heater. The web interface, Wi-Fi setup and MQTT architecture will follow [Solar2MQTT](https://github.com/softwarecrash/Solar2MQTT).

Display variants: `pio run -e hosyond_4` includes the Hosyond/E32R40T display and touch UI; `pio run -e hosyond_4_headless` uses the same wiring without any display library. The existing ESP32/C3 environments also omit display code. See [Hosyond wiring and calibration](docs/HosyondDisplay.md).

## Project preparation

Open [web/index.html](web/index.html) in a browser to try the interactive English dashboard in P1. The demo supports mode changes, P3 temperature entry and navigation to Settings. Append `?demo=p1`, `?demo=p2` or `?demo=p3` to see sample data. The P3 preview also shows how an unmapped fault is displayed.

The [interface draft](docs/interface.md) describes the dashboard data, MQTT control and status topics, and the optional Home Assistant discovery setting.

The ESP32 reads two DS18B20 sensors for flow and return temperature on a shared 1-Wire bus. Assign the sensors by their ROM addresses once installed. Conversion is nonblocking, readings are CRC checked, and disconnected/unassigned readings are null. Measurements are shared by HTTP, MQTT and the optional local display.

The ESP32 dashboard now uses live WH-A status through the TJA1020. Local file previews remain demonstrations. Status queries, known fault mappings and explicit start/stop requests are implemented; MQTT integration and program/temperature-setting writes remain pending.

## WH-A status connection

UART2 uses 9600 8N1, with RX GPIO16, TX GPIO17 and NSLP GPIO22 by default. The existing pages retain their layout. The heater configuration API selects AUTO, PASSIVE or POLL; status diagnostics are included in /api/status. The existing power button now sends captured start/stop commands and waits for matching acknowledgement. Program and temperature edits remain unavailable on hardware. See [wiring and bench checks](docs/communication/TJA1020.md).

## ESP32 network setup

The network manager, settings storage, Wi-Fi setup page and scan/save flow come from Solar2MQTT revision dab831a14d302b807700c51fbbd813dbee651878. The original license is in [licenses/Solar2MQTT.txt](licenses/Solar2MQTT.txt).

The initial PlatformIO target is wemos_d1_mini32. Build and upload the firmware. The Solar2MQTT pre-build script compresses the web assets and embeds them in the application image:

```sh
pio run -e wemos_d1_mini32 -t upload
```

With no usable saved Wi-Fi connection, connect to Hcalory-WH-A-AP. Open http://192.168.4.1 if the portal does not open automatically. Click a scanned network to expand its password field and connect. Network settings also support a fallback network, BSSID locking, static IP, AP password and web login. The Wi-Fi list requires a running ESP32 because the ESP32 performs the scan. Ethernet is disabled for this board. In setup AP mode, the root serves network setup and other pages redirect there.

## Firmware updates

The firmware page uses the Solar2MQTT GitHub updater and manual upload flow. The updater checks releases in softwarecrash/Hcalory-WH-A. For GitHub OTA, attach the application image as Hcalory-WH-A_wemos_d1_mini32_V<version>.bin.ota to the corresponding GitHub release. Update FIRMWARE_VERSION in platformio.ini for each build. Use the application image for manual upload as well. Both update paths include all web assets.

## Device settings and backup

Device Settings lists DS18B20 sensors on the configured bus pin (GPIO21 on the classic board). The bus inventory refreshes every ten seconds. Assign detected sensors to Flow and Return and save their ROM addresses to NVS; assignments take effect without restarting. A saved sensor that is disconnected remains visible as not detected. Use externally powered three-wire sensors and the shared data-line pull-up. Conversion runs asynchronously, so the 800ms conversion window does not block heater communication. Failed reads clear the corresponding measurement at the next acquisition cycle, approximately every two seconds.

The MQTT topic prefix defaults to hcalory-wh-a. The Firmware Update page can download the stored configuration as JSON and restore it after confirmation. The backup includes network credentials and sensor assignments. Restore replaces stored settings and restarts the ESP32.

Pin defaults are configured with build_flags in platformio.ini. Change RX, TX and NSLP under Settings → Device Settings → Heater connection, then save and restart. Saved pins override the compiled defaults; Build defaults are displayed for reference; saved pins are edited manually.

## ESP32-C3 SuperMini

Build: `pio run -e esp32_c3_supermini`. Upload: `pio run -e esp32_c3_supermini -t upload`.
The target uses the ESP32-C3 DevKitM-1 board profile (4 MB flash), native USB Serial/JTAG with CDC logging, and UART1 for the heater. The classic ESP32 target retains UART2. OTA assets must use the environment-specific name: `Hcalory-WH-A_esp32_c3_supermini_V<version>.bin.ota`; the C3 will not select the classic ESP32 OTA image.

Default C3 wiring: TJA RX to GPIO4, TJA TX to GPIO5, TJA SLP to ESP 3V3 (NSLP default -1, externally enabled). DS18B20 uses GPIO3; status LED is reserved on GPIO8. Pins remain configurable under Device Settings. USB GPIO18/19, boot GPIO2/8/9 and flash GPIOs are excluded from the heater pin list. Do not restore classic ESP32 pin settings without changing them for the C3.

For the first upload, if USB is not detected, hold BOOT, tap RESET and release BOOT, then select the newly enumerated port. No firmware waits for a connected USB monitor at boot.

## Live log and interface

Web Serial shows the application's live network, WH-A and health messages through GET /api/log. It mirrors USB application logging into an 8 KiB RAM ring, reads by cursor and bounds the browser view to 100,000 characters. Copy log works on HTTP with a clipboard fallback. Pause autoscroll keeps the reading position while receiving continues. The page reconnects after temporary failures and indicates overwritten/restarted logs. ROM boot output and framework-internal errors are USB-only.

The existing web login protects the log endpoint. Setup AP mode retains its network-setup-only routing. Debug Tools and the empty Heater Settings page have been removed; connection pins remain in Device Settings. All pages use the shared color palette and animated background. MQTT settings are saved and applied after restart; see docs/MQTT.md for Home Assistant discovery and control.

## MQTT and Home Assistant

Configure the TCP broker, credentials and a distinct topic prefix under Settings > MQTT. Enable Home Assistant discovery to add this bridge as a device with program selection, P1 time/maximum temperature, shared P2/P3 limits, start/stop buttons, status/fault/voltage and experimental temperature sensors. Discovery is off by default. A blank broker host disables MQTT. See [MQTT setup and command reference](docs/MQTT.md).

## Tank sensor

Optional HC-SR04 support is configurable under Device Settings > Tank sensor. Default pins: C3 TRIG6/ECHO7; classic ESP32 TRIG25/ECHO26, defined in platformio.ini and overridable in the web UI. The sensor starts disabled. Configure distances for empty/full and optionally litres. Dashboard, MQTT and HA expose the filtered level, distance and estimated volume. Echo capture does not block heater polling. See [wiring and calibration](docs/TankSensor.md); a 5 V ECHO requires 3.3 V level adaptation.
