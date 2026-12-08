# Flashing guide: Now Playing frame

About an hour the first time, most of it waiting for downloads. No soldering is
needed for these steps. Do them on the bench, with the panel plugged into the
board, before it goes into the enclosure.

## What you need

- The EE02 board with the 13.3" panel connected (ribbon in, latch closed)
- A USB-C **data** cable (some charging cables carry power only; if your
  computer doesn't see the board, try another cable)
- A Mac or PC
- Your phone
- A Spotify **Premium** account. Since February 2026 Spotify only lets Premium
  accounts own developer apps.

## 1. Make a Spotify developer app (5 minutes)

1. Go to **developer.spotify.com/dashboard** and log in with your Spotify account.
2. Click **Create app**.
   - App name: `Now Playing frame` (anything works)
   - App description: `Kitchen display`
   - Redirect URI: type exactly `http://127.0.0.1:8888/callback` and click **Add**
   - Under "Which API/SDKs are you planning to use?", tick **Web API**
3. Accept the terms and **Save**.
4. Open the app's **Settings** and copy the **Client ID** (a long string of letters
   and numbers). You'll paste it into the frame later. You do **not** need the Client secret.

If anyone else in the house wants the frame to follow their Spotify, add their
email under **User Management** (up to 5 people in Development Mode).

## 2. Install Arduino IDE and the ESP32 support

1. Download **Arduino IDE 2** from arduino.cc/en/software and install it.
2. Open it, then go to **Tools → Board → Boards Manager**.
3. Search **esp32**, find **esp32 by Espressif Systems** and install version
   **4.0 or newer**. This takes a few minutes.

## 3. Install three libraries

1. **Seeed_GFX2** (the display library). On github.com/Seeed-Studio/Seeed_GFX2
   click **Code → Download ZIP**. In Arduino IDE choose
   **Sketch → Include Library → Add .ZIP Library…** and pick the ZIP.
   If you ever installed **TFT_eSPI** or the older **Seeed_GFX**, remove them
   (Library Manager → Remove). They clash with Seeed_GFX2.
2. **Tools → Manage Libraries…**, search **ArduinoJson** (by Benoit Blanchon),
   install version **7.x**.
3. Same place, search **JPEGDEC** (by Larry Bank) and install it.

## 4. Open the firmware and set up the board options

1. Copy the `NowPlaying` folder somewhere on your computer, such as Documents/Arduino.
2. Double-click `NowPlaying/NowPlaying.ino`. Arduino IDE opens it with all its tabs.
3. Plug the board into the computer with the USB-C cable. Leave the power bank and
   toggle out of it for now.
4. In the **Tools** menu set:

| Setting | Choose |
|---|---|
| Board | **XIAO_ESP32S3_PLUS** (under esp32) |
| Port | the new port that appeared, e.g. `/dev/cu.usbmodem…` (Mac) or `COM5` (Windows) |
| USB CDC On Boot | **Enabled** |
| PSRAM | **OPI PSRAM** (essential: the big panel needs it) |
| Flash Size | **16MB (128Mb)** |
| Partition Scheme | **16M Flash (3MB APP/9.9MB FATFS)** (leaves room for updates over Wi-Fi) |

## 5. Upload

1. Click **Upload** (the → arrow). The first build takes a few minutes, later ones
   less than a minute.
2. When it says "Hard resetting via RTS pin…" it's done.

**If it can't connect:** hold the board's **BOOT** button, tap **RESET**, release
BOOT, then click Upload again. Afterwards press RESET once.

**If the build fails:** copy the first red error line and send it to me. The code
hasn't been through the ESP32 compiler yet, so a small fix on the first build
wouldn't be a surprise.

## 6. Check it on the bench

1. Open **Tools → Serial Monitor** and set it to **115200 baud**. Press RESET.
2. You should see `[boot] Now Playing 1.0.0` and a line listing the three buttons.
3. **Check the buttons.** Hold each on-board key while you press RESET and read the
   `[boot] buttons:` line. KEY1 should show as CHECK NOW (GPIO2) and KEY2 as WI-FI
   SETUP (GPIO3). If they're the other way round or don't respond, swap the numbers
   in `config.h` and upload again.
4. After about 20 seconds the panel shows **"Let's get connected"**. That proves the
   panel, the PSRAM setting and the library work.

## 7. Connect it to your Wi-Fi (from your phone)

1. On your phone, open Wi-Fi settings and join **NowPlaying-Setup** (no password).
2. A setup page pops up. If it doesn't, open a browser and go to `http://192.168.4.1`.
3. Fill in:
   - **Network name** (2.4 GHz network; the ESP32 can't use 5 GHz-only networks)
   - **Password**
   - **Client ID** from step 1
   - The rest can stay as it is. Untick "Show artist, album and year" for cover-only.
4. Tap **Save**. The frame restarts and joins your Wi-Fi.
5. Switch your phone back to your home Wi-Fi.

To change Wi-Fi later, **hold WI-FI SETUP for 3 seconds** and the hotspot opens again.

## 8. Log in to Spotify (once)

About a minute after step 7 the panel shows **"Log in to Spotify"** with two addresses.

1. On your phone (on home Wi-Fi), open **http://nowplaying.local**. If that doesn't
   load, use the number address shown on the panel, like `http://192.168.1.42`.
2. Tap **Log in with Spotify** and approve.
3. Your browser then shows an error page at `127.0.0.1`. **That's expected.** Tap
   the address bar, copy the whole address (it contains `?code=…`), go back to the
   frame's tab, paste it into the box, and tap **Finish login**.
4. You'll see "You're in". Play something on Spotify. Within a few seconds the
   frame starts its refresh, which takes about 20 seconds with a little flashing.

The frame keeps its login and refreshes it by itself. You won't need to do this
again unless you revoke access in your Spotify account or change the Client ID.

## 9. Updating the firmware later, over Wi-Fi

Your panel's USB-C socket only carries power, so updates go over Wi-Fi:

1. In Arduino IDE, with the same Tools settings, choose
   **Sketch → Export Compiled Binary**. The `.bin` file appears in a `build`
   folder inside the sketch folder (Sketch → Show Sketch Folder). Use
   `NowPlaying.ino.bin`, not the bootloader or merged files.
2. **Hold CHECK NOW for 5 seconds.** The panel shows "Maintenance mode".
3. On your phone or computer open **http://nowplaying.local/update**, choose the
   `.bin` and tap **Install update**. It restarts by itself.
4. Or, while in maintenance mode, pick the frame under **Tools → Port** (network
   ports) in Arduino IDE and click Upload as normal.

Press CHECK NOW again to leave maintenance mode, or it ends by itself after 10 minutes.
Maintenance mode also has the settings page, where you can change the look, timings,
time zone, and set an **admin password** for these pages (recommended once it's working).

## 10. Final assembly notes

- Wire CHECK NOW across KEY1 and WI-FI SETUP across KEY2, as on the wiring diagram.
- **Don't switch off during a refresh** (the 20 seconds of flashing). The panel can
  be left with a half-drawn or yellow-tinted image. Switching back on fixes it on
  the next redraw (press the board's KEY3, or wait for the next album).
- Some power banks switch themselves off when the current is very low, as it is
  between checks. If the frame stops updating after a while on the bank, look for
  the bank's "low current" or "always on" mode, or try another bank.

## Troubleshooting

| What you see | What to do |
|---|---|
| Upload can't find the board | Different USB-C cable; BOOT + RESET trick in step 5 |
| "PSRAM" or memory errors in Serial Monitor, blank panel | Tools → PSRAM → **OPI PSRAM**, upload again |
| Panel never changes from setup screen | Did you save on the setup page? Check that the network name is spelled exactly right |
| "No Wi-Fi" on the panel | Router on? 2.4 GHz? Hold WI-FI SETUP 3 s to re-enter details |
| `nowplaying.local` doesn't load | Use the number address shown on the panel. Some Android phones don't support `.local` |
| "Login failed: INVALID_CLIENT" or "redirect URI" | Client ID copied wrongly, or the Redirect URI in the Spotify app isn't exactly `http://127.0.0.1:8888/callback` |
| Login works but nothing appears | Is your Spotify account the app's owner or listed in User Management? Is music actually playing (not just open)? |
| Frame is behind by a few seconds | Normal: it checks every 15 s at most while playing, then the refresh takes ~20 s. Set a shorter check time in Settings (uses more power) |
| Cover shows as text only | That cover couldn't be decoded (rare). The next album will be fine |
| Panel shows "Log in to Spotify" again later | The login was revoked or expired. Repeat step 8 |

The Serial Monitor (115200 baud, with the USB cable connected) shows what the frame
is doing on every wake, which is the quickest way to find a problem.
