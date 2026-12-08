# Fonts

The bitmap fonts in this folder were generated with `tools/make_fonts.py` from:

| Font | Used for | Licence |
|---|---|---|
| Inter and Inter Display (Rasmus Andersson) | standard and 2010s-20s artist, 1950s-60s titles, setup screens | SIL Open Font License 1.1 |
| Caladea (Carlo de Fabritiis, Huerta Tipográfica) | album lines, 1970s-80s artist | SIL Open Font License 1.1 / Apache 2.0 |
| JetBrains Mono (JetBrains) | 1990s-2000s theme, web addresses | SIL Open Font License 1.1 |

All allow embedding in software. To change a face or size, edit the `FONTS` list in
`tools/make_fonts.py`, run it with Python 3 and Pillow, and update the includes in `render.cpp`.
