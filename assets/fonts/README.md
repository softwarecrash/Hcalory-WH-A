# Display font source

NotoSans-Regular.ttf is the original hinted regular font from the Noto Project:
https://github.com/notofonts/noto-fonts/blob/main/hinted/ttf/NotoSans/NotoSans-Regular.ttf

Copyright and SIL Open Font License 1.1 are retained in OFL.txt.

Only generated printable ASCII glyphs at 12, 18 and 28 pixels enter the display firmware. The original TTF is a development asset and is not embedded. Regenerate src/display/NotoFonts.h with:

```
python -m pip install Pillow==12.1.0
python tools/generate_display_fonts.py
```

The generated VLW arrays contain 8-bit alpha masks, not enlarged monochrome glyphs. Font data totals 52,435 bytes. Three persistent LovyanGFX font objects use approximately 2.5 KiB of heap for glyph metadata. Non-display environments exclude these sources and data.
