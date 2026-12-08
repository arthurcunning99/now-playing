# Now Playing

A 13.3" six-colour e-ink frame for the kitchen that shows the album playing on
Spotify, like a screen-printed record sleeve. It is meant as a piece of
furniture and a talking point: flush plywood body, no bezel, cover art centred
with bars tinted by the album's main ink, and type that follows the album's
decade.

![Kitchen wall render](mockups/house/9c-kitchen-wall-currents.jpg)

## What's here

| Folder | What it is |
|---|---|
| [`firmware/now-playing-firmware/`](firmware/now-playing-firmware/) | Arduino sketch for the Seeed XIAO ePaper kit EE02 (ESP32-S3 + 13.3" Spectra 6). Start with its [README](firmware/now-playing-firmware/README.md) and [FLASHING-GUIDE](firmware/now-playing-firmware/FLASHING-GUIDE.md). Host tests in `test/`, font generator in `tools/`. |
| [`firmware/colour-blend-theme/`](firmware/colour-blend-theme/) | Optional "Blend" colour theme as a patch on v1.0.0 (not merged). |
| [`design/`](design/) | Design file Rev D (`now-playing-design-file-rev-d.pdf`, source `doc.html`), consumer brochure (`now-playing-brochure.pdf`, source `.html`), renders, dithering and colour-blend studies, and the interactive page (`now-playing-page/`). |
| [`mockups/`](mockups/) | Panel mockups, decade typography themes, house/lifestyle renders (with the Blender script), wiring diagrams, switch options. |

## Hardware in one paragraph

Seeed XIAO EE02 driving a 13.3" E Ink Spectra 6 panel (1200 x 1600), set into a
routed ply stack (3 mm front skin + 18 mm core) with an open back. Controls and
a single USB-C socket sit on the right edge: a rocker on/off switch, CHECK NOW
and WI-FI SETUP. A pass-through power bank sits inside; battery life is
estimated at 2-3 weeks. Full BOM, wiring and assumptions are in the design PDF.

## Status

Firmware v1.0.0: rendering, scheduling and PKCE are tested on desktop; board
code is type-checked only and has not yet been compiled or run on hardware.

## Notes

- No credentials are stored in this repo. Wi-Fi and Spotify login are entered
  on the device's setup page; the Spotify refresh token stays on the device.
- Mockups, previews and the interactive page use real album covers for
  illustration. Keep this repository private.
- PDFs are rebuilt from the HTML sources with Chrome's `--print-to-pdf`.
