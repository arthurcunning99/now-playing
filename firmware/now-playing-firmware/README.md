# Now Playing: firmware

A 13.3" six-colour e-ink frame for the kitchen that shows the album you're
playing on Spotify, like a screen-printed record sleeve. Cover centred, bars
above and below in the cover's main ink, artist, album and year set in a
typeface that follows the album's decade.

**Hardware:** Seeed XIAO ePaper DIY Kit EE02 (XIAO ESP32-S3 Plus driving a
13.3" E Ink Spectra 6 panel, 1200 x 1600 portrait), a power-cutting toggle,
and CHECK NOW and WI-FI SETUP buttons wired across the board's KEY1 and KEY2.

**To build and flash it, follow [FLASHING-GUIDE.md](FLASHING-GUIDE.md).**

## What it does

| | |
|---|---|
| Now playing | Asks Spotify's Web API (`/me/player/currently-playing`) on each wake. Redraws only when the album changes. |
| Sleep | Deep-sleeps until about 2 s after the track should end, at most 15 s while music plays, 2 min when paused, 15 min overnight (00:00-07:00) when nothing plays. All adjustable. Backs off on errors and obeys Spotify's `Retry-After`. |
| Look | Floyd-Steinberg dithering to the six inks, with a gentle saturation lift. Bars take the cover's main ink: a coloured ink if it covers at least 18% of the cover, otherwise black or white. Text is crisp 1-bit type, never dithered. |
| Decade themes | From `album.release_date`: 1950s-60s liner notes (heavy caps, rules), 1970s-80s gatefold (italic serif, four-ink stripe), 1990s-2000s fanzine (monospace, reversed year block), 2010s-20s (tracked capitals, hairlines). Podcasts and unknown years use the standard theme. Remasters show their reissue year (accepted). |
| Wi-Fi setup | Hold WI-FI SETUP 3 s: the frame opens the hotspot `NowPlaying-Setup` with a setup page. |
| Spotify login | Once, from a phone or laptop at `http://nowplaying.local`, using PKCE, so there's no client secret. The refresh token is stored only on the device. |
| Updates | Hold CHECK NOW 5 s for maintenance mode. Upload a new `.bin` at `http://nowplaying.local/update`, or use Arduino IDE's network port. |
| Buttons | CHECK NOW: check straight away. KEY3 on the board: redraw the current cover. |

## Files

```
NowPlaying/            Arduino sketch (open NowPlaying.ino)
  config.h             pins, names, defaults: the only file you might edit
  NowPlaying.ino       wake, check, draw, sleep
  render.*  canvas.*   layout, decade themes, dithering, text (plain C++)
  schedule.*           sleep timing (plain C++)
  spotify.*  pkce.*    Spotify tokens, now-playing, cover download, PKCE
  portal.*             setup hotspot, local web pages, OTA upload
  display.*            hands the frame to the panel (Seeed_GFX2)
  net.*  settings.*  cover.*
  fonts/               generated 1-bit fonts and their licences
tools/make_fonts.py    regenerates the fonts
test/                  desktop tests and preview renderer
docs/previews/         simulated frames (contain album art, keep private)
```

## Desktop test

The layout, dithering, sleep timing and PKCE code is plain C++, so it runs on a computer:

```
cd test
g++ -O2 -std=c++17 -I../NowPlaying host_test.cpp ../NowPlaying/{canvas,render,schedule,pkce}.cpp -o host_test
./run.sh /path/to/folder/of/cover/jpgs     # needs Python 3 with Pillow and numpy
```

It checks SHA-256 and PKCE against the RFC 7636 test vector, the UTF-8 to
Latin-1 folding, the theme choice and the sleep rules, then writes a preview
image per cover.

## Status and limits

- Rendering, sleep timing and PKCE are tested on a desktop. The board-side code
  was type-checked against the real ArduinoJson and JPEGDEC headers and stubs of
  the ESP32 core 4.0 APIs, but has **not yet been compiled with the ESP32
  toolchain or run on the hardware**. Expect a small fix or two on the first build.
- The button GPIOs (2, 3, 5) come from FrameOS's and an ESPHome package's reading
  of Seeed's EE02 schematic. The boot log prints each button's state, so check them on the bench.
- Spotify Development Mode needs the app owner to have Premium (since Feb 2026)
  and allows up to 5 users.
- Text uses Latin-1, so accented European names work but Japanese, Korean,
  Chinese and Cyrillic characters are left out. If nothing is left, that line stays blank.
- Covers that are progressive JPEGs may not decode. Then the frame draws a typographic sleeve.

Personal hobby project. Album art belongs to its rights holders.
