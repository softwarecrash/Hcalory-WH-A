# Project conventions

- Use Solar2MQTT as the reference for firmware architecture, web UI, network setup, MQTT and OTA.
- Write Markdown files and other project documentation in English.
- Compress and embed web assets in the application image at build time. Deploy the application image with its web UI together.
- Serve network setup at the root URL in setup AP mode. Keep access limited to network setup and its supporting assets and APIs.
- Keep the interface in English and preserve the Solar2MQTT network selection flow, including password entry directly below the selected network.
