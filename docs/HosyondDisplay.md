# Hosyond 4-inch / LCDWIKI E32R40T

## Environment selection

`pio run -e hosyond_4` builds for the original ESP32-WROOM-32E board with ST7796S LCD and XPT2046 resistive touch. This is not an S3 or capacitive-touch board.

`pio run -e hosyond_4_headless` uses the same board and external wiring, with the backlight off and no display UI/library. The existing wemos_d1_mini32 and esp32_c3_supermini environments also exclude all display sources.

Only hosyond_4 declares LovyanGFX 1.2.36 and WH_A_HAS_DISPLAY. Common build_src_filter excludes src/display; the display environment overrides it. Display includes, global object and setup/loop calls are conditional. Each environment has its own FIRMWARE_TARGET for OTA image selection. Default environment and OTA partitions remain unchanged.

## External wiring defaults

| Function | GPIO |
|---|---:|
| Heater RX from TJA RXD | 32 |
| Heater TX to TJA TXD | 25 |
| TJA NSLP/SLP | -1; external 3.3 V enable |
| SR04 TRIG | 18 |
| SR04 ECHO, after level adaptation | 19 |
| Shared DS18B20 bus | 23 |

Defaults are in platformio.ini. TJA RXD needs a suitable pull-up to 3.3 V. A 5 V SR04 ECHO requires level adaptation. Both DS18B20s share GPIO23 and a suitable 1-Wire pull-up.

LCD uses CS15, DC2, SCLK14, MOSI13, MISO12, BL27 and reset shared with EN. Touch shares SPI plus CS33 and IRQ36. These pins, RGB LEDs16/17/22, audio4/26, battery34, boot0 and UART0 pins1/3 are reserved in both Hosyond variants. SD CS5 is held inactive. Optional GPIO18/19/23 are usable only when SD/SPI expansion is unused.

GPIO35/39 are allowed for input, never output. Heater and tank settings reject pin collisions. Saved settings override build defaults; do not restore unchanged C3/classic wiring onto this board. Invalid stored wiring must be corrected under Device Settings; no silent automatic remapping is performed.

## Local UI and touch

Tap the Wi-Fi symbol in the Home header to scan nearby networks. Four networks per page show signal strength and open/locked state, with Previous, Next and Scan controls. Select an SSID to open the password keyboard: Shift, symbols, Show/Hide, Delete and Space cover printable ASCII, with a 63-character limit. Connect attempts last at most 20 seconds without blocking heater polling. Only a successful connection saves the new primary SSID/password and clears its BSSID lock; the fallback network and IP settings are retained. Failed attempts retain previous credentials and resume the normal connection/AP fallback. Password drafts are cleared when leaving the editor or submitting. The shared web scan cache is reused. Hidden SSIDs and enterprise authentication are not configured by this trial UI. Priming navigation locks and wake-only touch handling also apply to these pages. Wi-Fi setup and its keyboard are compiled only in the display environment.

The backlight switches off after 60 seconds without touch while the heater is idle, reporting a known fault, or unreachable. A touch wakes the screen and is consumed through release, so it cannot also press a control. Connected active states (including startup, priming and unclassified operating/afterrun states) keep the screen on and wake it automatically. Heating communication, sensor sampling and touch detection continue with the backlight off.

The 480x320 landscape UI draws text and geometric shapes directly, with a small antialiased settings icon. No LVGL, sprite or full-screen RAM framebuffer. Values/buttons redraw when changed; full clears occur on page transitions. The E32R40T power/gamma register values are applied after panel initialization. Audio is kept off.

The rear RGB LED follows this priority: backlight off = LED off; heater fault = red; heater unreachable = blinking red; Wi-Fi disconnected/disabled = blue; configured MQTT disconnected = yellow; active heater = magenta; idle = green. MQTT disabled by configuration does not count as a fault. Active includes startup, priming and unknown non-idle operating states. The LED uses active-low GPIO22 red, GPIO16 green and GPIO17 blue, per the [LCDWIKI specification](https://www.lcdwiki.com/res/E32R40T/E32R40T_E32N40T_Specification_V1.0.pdf). It is only enabled in the display firmware; the headless variant keeps the LEDs off.

Text uses antialiased Noto Sans at 12, 18 and 28 pixels, with printable ASCII subsets embedded as VLW data only in the display environment. Text fitting and button centering use actual glyph widths. Three font metric tables are loaded once at startup (about 2.5 KiB total), with no allocation on redraw. Source font and SIL OFL license are in assets/fonts; regenerate the checked-in header using tools/generate_display_fonts.py with Pillow 12.1.0. Firmware builds do not need Pillow or a font download.

Local controls cover P1/P2/P3, P1 time/maximum, shared P2/P3 limits, confirmed start and immediate stop. Editors use +/- with Apply/Back. Unknown heater state labels stop explicitly as an unconfirmed send. Commands share executeHeaterCommand with HTTP/MQTT, preserve companion values and show actual heater readback. Boot, redraw and calibration send no heater commands.

Home uses the actual WH-A technical illustration from the manufacturer manual. Internal temperatures have leader lines to the housing; valid external flow/return readings have leader lines to the top water connections. The exhaust callout remains below its outlet. The right-hand reservoir is a simple technical drawing with shallow top/right faces, a round filler port and a liquid fill proportional to the measured level. Percentage and volume are inside the reservoir; no distance is displayed. Missing tank data remains unknown (`-- %`). Faults are shown in red and take priority over command messages. Heater settings are reached through the header gear.

Heater artwork source: [Hcalory WH-A user manual, cover](https://cdn.shopify.com/s/files/1/0565/0507/3707/files/wh-a-water-heating-user-manual.pdf). `tools/extract_heater_artwork.py manual.pdf` extracts the black drawing paths and approximates curves at display resolution, removes duplicate/zero-length segments, and produces `src/display/HeaterArtwork.h`. PyMuPDF is needed only for regeneration. The 4,606 line segments occupy 18,424 bytes in flash, with no RAM framebuffer. The illustration redraws only on page entry or heater-connection changes, inside a single SPI transaction. Coordinates are stored at 170 pixels wide and rendered at 1.2x (204 pixels); the preview uses the same coordinates and scaling.

Internal 1 (byte 7) and Internal 2 (byte 12) use a provisional raw-minus-50 Celsius estimate. Their final water/system assignment and physical sensor positions remain unconfirmed; housing leaders illustrate association with the heater. Flow/return leaders appear independently only for valid external readings. The reservoir text is clipped and rendered against the appropriate background above/below the liquid surface, preserving antialiasing and contrast at every level without a label panel or framebuffer.

Assigned external DS18B20 flow/return readings appear at the top water connections only while valid. These are independent measurements, not inferred from the internal bytes or heater connectivity. TemperatureSensors owns all 1-Wire access in the main loop, caches the inventory for settings requests, waits asynchronously for conversion, verifies scratchpad CRC/configuration/range and publishes null on failed reads. HTTP, MQTT and the local display all overlay the same external readings after heater status is written. Probe assignment changes invalidate old readings immediately.

The home view matches the approved 480x320 side-view preview. Two aligned columns contain Supply/Internal 1/Internal 2/Dosing pump and Flow/Return/Blower/Water pump, with exhaust below the heater. Each value has a fixed panel, caption and unit; short orthogonal leaders point towards the drawing or separate external pump symbols. The two water-port leaders are dashed and run close to the ports. Internal 1/2 retain the existing T7/T12 telemetry; their exact physical sensor assignment remains unresolved. The tank is omitted from Home, but its readings and configuration remain available in Live data, the web UI and MQTT.

The header contains Wi-Fi strength with the official MQTT symbol directly beside it (green when connected, muted otherwise), centred muted status text and the rounded settings gear. The former Heater online/offline text and coloured dot are removed. Status text shows state, program and the matching time/temperature settings, e.g. Idle / P3 Min 50 C / Max 70 C. When the heater is disconnected, only Heater offline is shown in red in the centred header; program and temperature/time text are omitted. Its cache includes the state, mode and settings so acknowledgements and program changes redraw it immediately. The battery symbol and duplicated voltage have been removed; voltage is displayed only in the Supply panel. Only the gear and start/stop are touch targets on Home. Heater state, program and limits/time are centred in the header. The line above start/stop is empty normally and reserved for command messages and faults; faults take precedence and use the error colour.

The actual manufacturer Figure 2 side view replaces the previous perspective drawing. `tools/generate_display_assets.py` generates 4-bit alpha RLE masks: 6,283 bytes for the 170x128 heater and 281 bytes for the 24x24 official MQTT symbol. These are decoded directly to the LCD without a framebuffer; no image files or imaging libraries are loaded at runtime. The gear remains a 512-byte 32x32 alpha mask. The display source assets and attribution are documented in tools/assets/README.md. Repainting the drawing occurs only on page entry or a heater-connection change; independently cached value panels update as readings change.

The gear opens Settings: program, time/minimum and maximum share one row; below are Live data, Start/Stop fuel priming, Wi-Fi on/off, touch calibration and Back. Priming is enabled only with the shared API permissions; the active ESP session shows its remaining seconds and stops after at most two minutes. Program/value editors and data pages return to Settings. Live data opens read-only Sensors, Heater, Bus and Outputs tabs: temperature/raw values, external sensors, tank level/volume/state, program limits/time, remaining time when reported, command results, faults/control reason, bus mode/pins/timing, traffic/error counters, age, availability, raw frame and IP. Outputs reserves blower, dosing-pump and circulation-pump readings as Unassigned, with the unresolved bytes shown in hex/decimal/binary. No bit position or scaling is assigned to an actuator yet. Unavailable raw fields stay `--`. All data navigation is local and sends no heater command.

The local Wi-Fi switch stops STA/AP radio, reconnect attempts, DNS and mDNS while retaining saved network credentials. It is a runtime switch; Wi-Fi starts enabled after reboot. Re-enabling connects to saved candidates asynchronously, then falls back to the setup AP; the retry loop continues heater/tank/temperature sampling and touch handling. AP background retries also use this nonblocking path. MQTT observes network availability and disconnects while Wi-Fi is off. Network scans are rejected while the radio is disabled.

All rectangular display buttons use the same 32-pixel height and 5-pixel corner radius, including start/stop, program choices, +/- and touch calibration. Settings uses evenly spaced rows; Live data, Fuel priming, Wi-Fi, Calibrate touch and Back span the full content width (456 pixels). Program/time/temperature controls share one row. Back/Cancel occupy the footer, with Apply/START in a separate full-width row above, without overlapping touch targets.

Time/temperature values are centred horizontally and vertically between +/- using actual font metrics. Pressing +/- steps the local draft after 60ms debounce; holding repeats after 400ms, then every 100ms. Moving off the button, releasing, losing edit permission or changing pages cancels repetition; release adds no duplicate step. Time retains 10-minute steps and 10-90 minute bounds; temperature retains 1-degree steps and 30-85 C bounds per the manual. Only Apply sends settings to the heater. The preview mirrors this with pointer capture, cancellation and keyboard clicks; value-only redraw preserves focus.

The actuator panels preserve the existing unassigned mappings: unknown values display `--`, never an invented stopped/zero reading. A future verified mapping may supply blower RPM/percentage, dosing Hz/percentage, or a running state in these same panels. The Outputs data tab retains the raw bytes and mapping explanation. External Flow/Return temperatures remain independent of heater communication availability.

First boot requests three calibration crosshairs and a centre verification touch. Hold each cross briefly, then release. Mapping is saved in NVS after verification. Calibration is a state machine, so heater/tank polling continues. Recalibrate with Calibrate touch in Settings or by holding BOOT for two seconds after boot. The headless image preserves saved calibration.

## Verification

Native tests cover GPIO allocation/reservations, affine touch mapping with swapped axes, degenerate calibration and hitbox bounds. External-temperature decoding tests cover a valid DS18B20 scratchpad, CRC errors, absent/shorted bus patterns, resolution masking, negative values and range rejection. The preview exercises all data tabs, conditional external values, program/time edits, start/stop and offline controls. Legacy UART tests remain applicable. Build all targets and verify LocalDisplay/lgfx symbols occur only in hosyond_4.

The board has not arrived: real colours/orientation, touch calibration, SPI timing, redraw latency during UART traffic and external sensor operation still need hardware verification. No hardware upload or heater start was performed.

References: [LCDWIKI](https://www.lcdwiki.com/4.0inch_ESP32-32E_Display), [Hosyond reference/register tuning](https://github.com/johannstark/hosyond-esp32-4in-screen-reference), [LovyanGFX](https://github.com/lovyan03/LovyanGFX).

During fuel priming, the Settings button shows an m:ss countdown (2:00, 1:59, ...). The display immediately latches Settings on an accepted local start, and also enters Settings when priming is observed remotely. Back, data pages, program editors, Wi-Fi changes and calibration (including the BOOT shortcut) are blocked until fresh OFF is confirmed and the session is no longer active/uncertain. OFF remains the service action; lost telemetry or an unconfirmed stop does not unlock navigation. A stale pre-command idle snapshot cannot clear the latch. Native tests cover the latch/readback ordering and countdown; timed preview tests cover navigation, OFF, auto-stop and connection loss.

Connector layout: use the I2C expansion connector (GPIO32 RX, GPIO25 TX, 3.3 V, GND) for the TJA logic connection and external SLP enable. The transceiver still needs its heater-side supply. On the SPI expansion connector use GPIO18 for SR04 TRIG, GPIO19 for level-adapted ECHO and GPIO23 for the shared DS18B20 data bus; GPIO21 remains spare. This SPI connector supplies signals only: distribute ground and sensor power separately (3.3 V for DS18B20, normally 5 V for HC-SR04). Do not use the SD slot or another SPI peripheral on these shared pins. Saved settings are not automatically migrated: set heater RX32/TX25/NSLP-1, tank TRIG18/ECHO19 and DS18B20 GPIO23 before using existing installations.
