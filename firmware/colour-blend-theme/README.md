# Colour-blend theme (firmware patch against v1.0.0)

Adds a second "Colour" setting: **Classic** (v1.0 behaviour, unchanged pixel for pixel) or
**Colour blend**, where each decade keeps its type and layout but its motifs are cut from the cover's inks.
Mockups: `mockups/10-colour-blend/`.

Apply from the `now-playing-firmware/` folder: `patch -p1 < ../colour-blend-theme/colour-blend.patch`

## What changes
- `render.*`: `ditherCover` also counts every cover pixel under one of the six inks (same pass, no extra cost):
  any real tint goes to its nearest colour, the rest to black or white by brightness (grey splits at mid-tone).
  `paletteFromStats()` turns that into a `CoverPalette`. The accent is the **most abundant ink overall, black,
  white and grey included**: a mostly black cover (Dark Side, Kind of Blue, Thriller) gets a black accent.
  Bars (ground): the opposite neutral when the accent is black or white; the cover's main neutral when the
  accent is a colour. Colours above 0.4% still feed the 70s stripe (Dark Side keeps its prism stripe), and a
  runner-up colour above 2% can set the 70s name in yellow. A yellow accent forces black bars.
  New `drawBlend()` paints bars + text per decade:
  - 1950s-60s: solid accent top bar, black caps + rule, heavy accent rule, year in an accent box
  - 1970s-80s: accent top band, italic serif name (yellow if the cover has yellow), stripe of the cover's own inks
  - 1990s-2000s: name on an accent "tape" strip with offset shadow, accent year block
  - 2010s-20s: plain top bar with accent keyline, whole bottom bar in the accent
- `RenderOptions.blend`, `Settings.blend` (NVS key `blend`), a select on the local settings page, wired in `NowPlaying.ino`.
- `test/host_test.cpp`: `NP_BLEND=1` and `NP_THEME=n` env vars; `test/runb.sh COVERS OUTDIR` renders all samples.

## Status
- Desktop: patch applies cleanly to v1.0.0, logic tests pass, classic previews are byte-identical to v1.0.
- Not compiled for the ESP32 yet (settings/portal/ino edits are small but untested on the board).
- Thresholds were tuned on the 10 sample covers (600 px, washed-out JPEGs); they may want retuning on real Spotify art.
