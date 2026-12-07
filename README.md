# Hcalory WH-A

ESP32 project for monitoring and controlling a Hcalory WH-A heater. The web interface, Wi-Fi setup and MQTT architecture will follow [Solar2MQTT](https://github.com/softwarecrash/Solar2MQTT).

## Project preparation

Open [web/index.html](web/index.html) in a browser to try the interactive English dashboard in P1. The demo supports mode changes, P3 temperature entry and navigation to Settings. Append `?demo=p1`, `?demo=p2` or `?demo=p3` to see sample data. The P3 preview also shows how an unmapped fault is displayed.

The [interface draft](docs/interface.md) describes the dashboard data, MQTT control and status topics, and the optional Home Assistant discovery setting.

The ESP32 will read two DS18B20 sensors for flow and return temperature on a shared 1-Wire bus. Assign the sensors by their ROM addresses once installed. The display choice is deferred.

Heater protocol, fault mappings and supported commands will be confirmed against the unit and its manual. The dashboard preview is local. ESP32 firmware and MQTT broker integration are pending.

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

Device Settings scans the DS18B20 bus on GPIO 21 for this board. Assign detected sensors to Flow and Return and save their ROM addresses to NVS. A saved sensor that is disconnected remains visible as not detected.

The MQTT topic prefix defaults to hcalory-wh-a. The Firmware Update page can download the stored configuration as JSON and restore it after confirmation. The backup includes network credentials and sensor assignments. Restore replaces stored settings and restarts the ESP32.
