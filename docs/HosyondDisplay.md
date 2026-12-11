# Hosyond 4-inch / LCDWIKI E32R40T

## Environment selection

`pio run -e hosyond_4` builds for the original ESP32-WROOM-32E board with ST7796S LCD and XPT2046 resistive touch. This is not an S3 or capacitive-touch board.

`pio run -e hosyond_4_headless` uses the same board and external wiring, with the backlight off and no display UI/library. The existing wemos_d1_mini32 and esp32_c3_supermini environments also exclude all display sources.

Only hosyond_4 declares LovyanGFX 1.2.36 and WH_A_HAS_DISPLAY. Common build_src_filter excludes src/display; the display environment overrides it. Display includes, global object and setup/loop calls are conditional. Each environment has its own FIRMWARE_TARGET for OTA image selection. Default environment and OTA partitions remain unchanged.

## External wiring defaults

| Function | GPIO |
|---|---:|
| Heater RX from TJA RXD | 35 |
| Heater TX to TJA TXD | 21 |
| TJA NSLP/SLP | -1; external 3.3 V enable |
| SR04 TRIG | 25 |
| SR04 ECHO, after level adaptation | 39 |
| Shared DS18B20 bus | 32 |

Defaults are in platformio.ini. GPIO35 is input-only and needs the external TJA RXD pull-up to 3.3 V; an internal pull-up is unavailable. A 5 V SR04 ECHO requires level adaptation. Both DS18B20s share GPIO32 and a suitable 1-Wire pull-up.

LCD uses CS15, DC2, SCLK14, MOSI13, MISO12, BL27 and reset shared with EN. Touch shares SPI plus CS33 and IRQ36. These pins, RGB LEDs16/17/22, audio4/26, battery34, boot0 and UART0 pins1/3 are reserved in both Hosyond variants. SD CS5 is held inactive. Optional GPIO18/19/23 are usable only when SD/SPI expansion is unused.

GPIO35/39 are allowed for input, never output. Heater and tank settings reject pin collisions. Saved settings override build defaults; do not restore unchanged C3/classic wiring onto this board. Invalid stored wiring must be corrected under Device Settings; no silent automatic remapping is performed.

## Local UI and touch

The 480x320 landscape UI draws text and geometric shapes directly, with a small antialiased settings icon. No LVGL, sprite or full-screen RAM framebuffer. Values/buttons redraw when changed; full clears occur on page transitions. The E32R40T power/gamma register values are applied after panel initialization. Audio and RGB LEDs are kept off.

Text uses antialiased Noto Sans at 12, 18 and 28 pixels, with printable ASCII subsets embedded as VLW data only in the display environment. Text fitting and button centering use actual glyph widths. Three font metric tables are loaded once at startup (about 2.5 KiB total), with no allocation on redraw. Source font and SIL OFL license are in assets/fonts; regenerate the checked-in header using tools/generate_display_fonts.py with Pillow 12.1.0. Firmware builds do not need Pillow or a font download.

Local controls cover P1/P2/P3, P1 time/maximum, shared P2/P3 limits, confirmed start and immediate stop. Editors use +/- with Apply/Back. Unknown heater state labels stop explicitly as an unconfirmed send. Commands share executeHeaterCommand with HTTP/MQTT, preserve companion values and show actual heater readback. Boot, redraw and calibration send no heater commands.

Home has a Wi-Fi signal-strength icon without a numeric dBm label (green station, gold AP, grey offline), an MQTT connection indicator and a heater connection indicator. Program names match the web UI: P1 Normal, P2 Cycle, P3 Constant temperature. The actual WH-A technical illustration from the manufacturer's manual cover is drawn as compact line segments, with voltage and exhaust-temperature callouts outside its silhouette. The right-hand jerrycan has sloping shoulders, carry handle and filler cap, with the Tank label and percentage inside. Its fill tracks the measured level; no distance is displayed. Missing tank data shows an empty neutral canister and `-- %`, not an assumed zero level. An opaque inset keeps text readable at every fill level. Fault code/description appear in red only when the status reports a fault; an active fault takes priority over the command message in the bottom status line. Program/settings controls are at the bottom, above the full-width start/stop button. Draw and touch geometry move together.

Heater artwork source: [Hcalory WH-A user manual, cover](https://cdn.shopify.com/s/files/1/0565/0507/3707/files/wh-a-water-heating-user-manual.pdf). `tools/extract_heater_artwork.py manual.pdf` extracts the black drawing paths and approximates curves at display resolution, removes duplicate/zero-length segments, and produces `src/display/HeaterArtwork.h`. PyMuPDF is needed only for regeneration. The 4,606 line segments occupy 18,424 bytes in flash, with no RAM framebuffer. The illustration redraws only on page entry or heater-connection changes, inside a single SPI transaction. Coordinates are stored at 170 pixels wide and rendered at 1.2x (204 pixels); the preview uses the same coordinates and scaling.

Home also shows the two internal temperatures as Internal 1 (byte 7) and Internal 2 (byte 12), without experimental UI markers. Their final water/system assignment remains unconfirmed; the existing Fahrenheit-to-Celsius interpretation is retained. Supply voltage appears inside the header battery. The enlarged canister uses a thin pressed-metal outline, integrated handle and recessed ribs, with an internal vertical level strip, percentage and volume when configured. There is no separate angled cap or large opaque label panel.

Assigned external DS18B20 flow/return readings appear at the top water connections only while valid. These are independent measurements, not inferred from the internal bytes or heater connectivity. TemperatureSensors owns all 1-Wire access in the main loop, caches the inventory for settings requests, waits asynchronously for conversion, verifies scratchpad CRC/configuration/range and publishes null on failed reads. HTTP, MQTT and the local display all overlay the same external readings after heater status is written. Probe assignment changes invalidate old readings immediately.

The home header contains Wi-Fi/MQTT/heater indicators, a car-battery outline with two posts on top containing supply voltage and V, and a rounded settings gear. The battery has no +/- marks, side contact or separate body callout. The gear uses a 32x32 4-bit alpha mask (512 bytes) generated by tools/generate_display_icons.py, blended directly into the header without a framebuffer. Home has only the gear and start/stop touch targets; program selection is displayed read-only. Enlarged heater/canister drawings use the space freed by moving the setting buttons. The separate angled canister-cap rectangle is removed.

The gear opens Settings: program, time/minimum and maximum share one row; below are Live data, Wi-Fi on/off, touch calibration and Back. Program/value editors and data pages return to Settings. Live data opens read-only Sensors, Heater and Bus tabs: temperature/raw values, external sensors, tank level/volume/state, program limits/time, remaining time when reported, command results, faults/control reason, bus mode/pins/timing, traffic/error counters, age, availability, raw frame and IP. Unavailable fields stay `--`. All data navigation is local and sends no heater command.

The local Wi-Fi switch stops STA/AP radio, reconnect attempts, DNS and mDNS while retaining saved network credentials. It is a runtime switch; Wi-Fi starts enabled after reboot. Re-enabling connects to saved candidates asynchronously, then falls back to the setup AP; the retry loop continues heater/tank/temperature sampling and touch handling. AP background retries also use this nonblocking path. MQTT observes network availability and disconnects while Wi-Fi is off. Network scans are rejected while the radio is disabled.

All rectangular display buttons use the same 32-pixel height and 5-pixel corner radius, including start/stop, program choices, +/- and touch calibration. Settings uses evenly spaced rows; Live data, Wi-Fi, Calibrate touch and Back span the full content width (456 pixels). Program/time/temperature controls share one row. Back/Cancel occupy the footer, with Apply/START in a separate full-width row above, without overlapping touch targets.

Time/temperature values are centred horizontally and vertically between +/- using actual font metrics. Pressing +/- steps the local draft after 60ms debounce; holding repeats after 400ms, then every 100ms. Moving off the button, releasing, losing edit permission or changing pages cancels repetition; release adds no duplicate step. Time retains 10-minute steps and 10-90 minute bounds; temperature retains 1-degree steps and 0-100 bounds. Only Apply sends settings to the heater. The preview mirrors this with pointer capture, cancellation and keyboard clicks; value-only redraw preserves focus.

First boot requests three calibration crosshairs and a centre verification touch. Hold each cross briefly, then release. Mapping is saved in NVS after verification. Calibration is a state machine, so heater/tank polling continues. Recalibrate with CAL on the home screen or by holding BOOT for two seconds after boot. The headless image preserves saved calibration.

## Verification

Native tests cover GPIO allocation/reservations, affine touch mapping with swapped axes, degenerate calibration and hitbox bounds. External-temperature decoding tests cover a valid DS18B20 scratchpad, CRC errors, absent/shorted bus patterns, resolution masking, negative values and range rejection. The preview exercises all data tabs, conditional external values, program/time edits, start/stop and offline controls. Legacy UART tests remain applicable. Build all targets and verify LocalDisplay/lgfx symbols occur only in hosyond_4.

The board has not arrived: real colours/orientation, touch calibration, SPI timing, redraw latency during UART traffic and external sensor operation still need hardware verification. No hardware upload or heater start was performed.

References: [LCDWIKI](https://www.lcdwiki.com/4.0inch_ESP32-32E_Display), [Hosyond reference/register tuning](https://github.com/johannstark/hosyond-esp32-4in-screen-reference), [LovyanGFX](https://github.com/lovyan03/LovyanGFX).
