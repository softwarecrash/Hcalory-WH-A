# Fuel priming: start and exit captured, 13.12.2026

Source: receive-only COM8 capture after installing full display/raw bus logging.
Original log: outputs/Fuel_Priming_COM8_20261213_141752.log in the task workspace.
Validated extracted frames: Fuel_Priming_Frames.csv. Byte positions start at 0.

With the original controller in its normal off state, it repeatedly sends:

`FA D0 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 D0 FB`

The heater replies with `EA D0 ...`, state byte 3 `F0`.

After the user holds SET + UP and confirms `P` on the display, the controller
changes to repeated requests, first captured at 14:19:32.995 +01:00:

`FA D1 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 D1 FB`

The first matching reply at 14:19:33.227 is:

`EA D1 00 F4 00 29 0C 44 1E 4B 41 00 45 00 07 05 41 00 56 EB`

Both request and reply are 20-byte frames with correct XOR checksums. The
correlation identifies repeated D1 requests with the controller's priming mode
and F4 as its reported heater state. The disconnected fuel pump's physical
operation is not established by this capture.

The user repeats SET + UP for about 2 seconds and confirms that the display
returns to normal. At 14:20:53.693 +01:00, D1 requests change back to:

`FA D0 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 D0 FB`

The next reply, at 14:20:53.926, confirms F0:

`EA D0 00 F0 00 29 0C 44 1E 4B 41 00 45 00 07 05 41 00 53 EB`

Thus the observed original-controller behaviour is repeated D1 requests during
P/priming and repeated D0 after leaving P. Both are normally sent approximately
once a second, with occasional shorter intervals. The captured P interval is
about 80.7 seconds. Whether maintaining D1 is necessary or whether it has a
heater-side timeout has not been tested; do not model it as a proven one-shot
command. B3 occurs in both F0 and F4 independently of these transitions; its
function remains unknown. No pump frequency is inferred from this recording.

The capture was then stopped and COM8 released. 455 complete parser-accepted
DISPLAY/RX frames were exported and all have correct XOR checksums. The raw
log also retains bytes not accepted by the parser.

D0/D1 replies are now accepted as full status frames, so the interpreted link
remains connected while the original display uses these commands. State F4 is
shown as Fuel priming. The write API and UI are implemented as described below.

## ESP control

POST /api/commands with `{"action":"set_priming","power":"on"}` starts a
volatile session, and power off requests D0. Device Settings provides ON/OFF;
the LCD Settings menu provides Start/Stop fuel priming. No command is sent by
loading either page. The same dispatcher accepts this action through the
existing MQTT JSON command topic; no additional HA control entity is introduced.

ON requires fresh F0, ownership of the bus, and no pending settings/power/priming
command. D1 is refreshed every 1000 ms, with a matching D1/F4 acknowledgement.
An absent reply after 700 ms, write failure, a refresh delayed by 2500 ms, or the
120-second software session limit switches to D0 stopping. This time limit is
an ESP policy, not a measured heater timeout. D0 is repeated at most once per
second for up to 5 seconds until a D0/F0 acknowledgement. A failed stop remains
marked as possibly active; manual OFF remains available even when telemetry
is stale, provided the ESP can own the bus. A fresh idle status clears that
uncertainty. Starting the burner and changing settings are blocked while a
priming session may still be active. A heater STOP requests priming shutdown
before the existing A0 command.

AUTO yields to the original display, and PASSIVE sends nothing. A session is
cancelled on loss of bus ownership and never resumes by itself. Priming state
is not stored in NVS and never restarts after reboot or browser reconnect.
The web UI follows confirmed heater state; accepting an HTTP command only
means queued. The LCD uses the same permissions, queue and result object.

Physical ESP-controlled pump operation is not yet tested. The observed original
controller start/exit frames and native state-machine/UI tests are the basis
for this implementation; no ON command is issued as part of build verification.
