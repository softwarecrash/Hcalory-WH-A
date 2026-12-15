# Display source artwork

`mqtt-icon-transparent.svg` is the current MQTT symbol from the
[MQTT community branding repository](https://github.com/mqtt/mqttorg-graphics/blob/master/svg/mqtt-icon-transparent.svg).
The branding repository permits its use to indicate MQTT support, including
derivative works, without implying endorsement. The display recolours it to
show broker connection state. The web dashboard uses the same SVG paths in its header and recolours them for connected, disconnected and disabled states. See [MQTT](https://mqtt.org/).

The heater side view comes from Figure 2 of the manufacturer's
[WH-A manual](https://cdn.shopify.com/s/files/1/0565/0507/3707/files/wh-a-water-heating-user-manual.pdf).
Regenerate both compact alpha masks using `tools/generate_display_assets.py`;
the manual and Python imaging packages are not required for firmware builds.
