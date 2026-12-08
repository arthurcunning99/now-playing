#include "config.h"
#include "portal.h"
#include "spotify.h"
#include "pkce.h"
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Update.h>
#include <ArduinoOTA.h>
#include <esp_random.h>

static WebServer server(80);
static DNSServer dns;
static Settings* S;
static PortalMode mode;
static bool restartPending = false, donePending = false;
static uint32_t restartAt = 0;
static String verifier, oauthState;
static String otaError;

// ---------------------------------------------------------------- helpers
static String esc(const String& in) {
  String o;
  o.reserve(in.length() + 8);
  for (char c : in) {
    switch (c) {
      case '&': o += "&amp;"; break;
      case '<': o += "&lt;"; break;
      case '>': o += "&gt;"; break;
      case '"': o += "&quot;"; break;
      case '\'': o += "&#39;"; break;
      default: o += c;
    }
  }
  return o;
}

static String hhmm(uint16_t m) {
  char b[6];
  snprintf(b, sizeof(b), "%02u:%02u", m / 60, m % 60);
  return b;
}
static uint16_t parseHHMM(const String& v, uint16_t def) {
  int c = v.indexOf(':');
  if (c < 1) return def;
  int h = v.substring(0, c).toInt(), m = v.substring(c + 1).toInt();
  if (h < 0 || h > 23 || m < 0 || m > 59) return def;
  return h * 60 + m;
}

static const char CSS[] PROGMEM = R"CSS(
<meta name="viewport" content="width=device-width,initial-scale=1">
<style>
body{font-family:-apple-system,system-ui,sans-serif;background:#efe9df;color:#1d1b18;margin:0;padding:0 18px 40px;max-width:560px;margin:auto}
header{background:#1d1b18;color:#efe9df;margin:0 -18px 22px;padding:22px 18px;letter-spacing:.35em;font-size:13px;text-align:center}
h1{font-family:Georgia,serif;font-style:italic;font-weight:700;font-size:28px;margin:8px 0 6px}
h1:before{content:"";display:block;width:56px;height:5px;background:#b3261e;margin-bottom:14px}
h2{font-size:13px;letter-spacing:.2em;text-transform:uppercase;margin:28px 0 8px;color:#6a5536}
label{display:block;font-size:14px;margin:14px 0 4px;font-weight:600}
input,select,textarea{width:100%;box-sizing:border-box;font-size:16px;padding:11px;border:1px solid #b9ae9c;border-radius:8px;background:#fffdf8}
input[type=checkbox]{width:auto;margin-right:8px}
.row{display:flex;gap:10px}.row>*{flex:1}
button,.btn{display:block;width:100%;box-sizing:border-box;text-align:center;font-size:17px;font-weight:700;padding:14px;margin-top:22px;border:0;border-radius:10px;background:#1d1b18;color:#efe9df;text-decoration:none}
.btn.green{background:#1db954;color:#06210f}
.note{font-size:14px;color:#5a5348;line-height:1.45}
code{background:#fffdf8;border:1px solid #d9cfbf;padding:2px 5px;border-radius:5px;font-size:13px;word-break:break-all}
.ok{color:#1e6b3a;font-weight:700}.bad{color:#b3261e;font-weight:700}
nav a{margin-right:14px;color:#1d1b18}
</style>)CSS";

static void sendPage(const String& title, const String& body) {
  String h = "<!DOCTYPE html><html><head><meta charset=utf-8><title>" + esc(title) + "</title>";
  h += FPSTR(CSS);
  h += "</head><body><header>NOW PLAYING</header>";
  if (mode != PORTAL_SETUP_AP)
    h += "<nav class=note><a href='/'>Settings</a><a href='/spotify'>Spotify</a><a href='/update'>Update</a><a href='/done'>Finish</a></nav>";
  h += "<h1>" + esc(title) + "</h1>" + body + "<p class=note style='margin-top:40px'>Firmware " NP_VERSION "</p></body></html>";
  server.send(200, "text/html; charset=utf-8", h);
}

// The local pages can change settings and install firmware, so protect them
// with the optional admin password. The setup hotspot needs a button press, so it doesn't.
static bool authed() {
  if (mode == PORTAL_SETUP_AP || S->adminPass.isEmpty()) return true;
  if (server.authenticate("admin", S->adminPass.c_str())) return true;
  server.requestAuthentication(BASIC_AUTH, "Now Playing", "Password needed");
  return false;
}

// ---------------------------------------------------------------- pages
static void pageSettings() {
  if (!authed()) return;
  String b;
  if (mode == PORTAL_SETUP_AP) {
    b += "<p class=note>Enter your home Wi-Fi and your Spotify app's Client ID. After saving, the frame "
         "restarts and joins your Wi-Fi. Then reconnect your phone to your home Wi-Fi and open "
         "<code>http://" MDNS_HOSTNAME ".local</code> to log in to Spotify.</p>";
  } else {
    b += "<p class=note>Spotify: ";
    b += S->refreshToken.length() ? "<span class=ok>logged in</span>" : "<span class=bad>not logged in</span> &middot; <a href='/spotify'>log in</a>";
    b += "<br>Wi-Fi: " + esc(S->ssid) + " (" + String(WiFi.RSSI()) + " dBm) &middot; IP " + WiFi.localIP().toString() + "</p>";
  }
  b += "<form method=post action='/save'><h2>Wi-Fi</h2><label>Network name</label><input name=ssid list=nets value=\"" + esc(S->ssid) + "\" autocapitalize=none>";
  if (mode == PORTAL_SETUP_AP) {
    b += "<datalist id=nets>";
    int n = WiFi.scanComplete();
    for (int i = 0; i < n && i < 25; i++) b += "<option value=\"" + esc(WiFi.SSID(i)) + "\">";
    b += "</datalist>";
  }
  b += "<label>Password</label><input name=pass type=password placeholder='";
  b += S->pass.length() ? "(unchanged)" : "";
  b += "'>";
  b += "<h2>Spotify</h2><label>Client ID</label><input name=client autocapitalize=none autocomplete=off value=\"" + esc(S->clientId) + "\">";
  b += "<p class=note>From your app at developer.spotify.com. Its Redirect URI must be exactly <code>" SPOTIFY_REDIRECT_URI "</code></p>";
  b += "<h2>Look</h2><label><input type=checkbox name=text value=1";
  if (S->showText) b += " checked";
  b += ">Show artist, album and year in the bars</label><label>Typography</label><select name=theme>";
  const char* names[] = {"Follow the release year", "Standard", "1950s-60s", "1970s-80s", "1990s-2000s", "2010s-20s"};
  for (int i = -1; i < THEME_COUNT; i++) {
    b += "<option value=" + String(i) + (S->themeOverride == i ? " selected>" : ">") + names[i + 1] + "</option>";
  }
  b += "</select>";
  b += "<h2>Timing</h2><label>While music plays, check at least every (seconds)</label><input name=cap type=number min=5 max=60 value=" + String(S->sched.playingCapS) + ">";
  b += "<label>When paused, check every (seconds)</label><input name=paused type=number min=30 max=1800 value=" + String(S->sched.pausedS) + ">";
  b += "<div class=row><div><label>Night starts</label><input name=qstart type=time value=" + hhmm(S->sched.quietStartMin) + "></div>";
  b += "<div><label>Night ends</label><input name=qend type=time value=" + hhmm(S->sched.quietEndMin) + "></div></div>";
  b += "<label>At night, when nothing plays, check every (seconds)</label><input name=night type=number min=60 max=3600 value=" + String(S->sched.nightS) + ">";
  b += "<label>Time zone (POSIX rule)</label><input name=tz list=tzs value=\"" + esc(S->tz) + "\"><datalist id=tzs>"
       "<option value='GMT0BST,M3.5.0/1,M10.5.0'>UK</option><option value='IST-1GMT0,M10.5.0,M3.5.0/1'>Ireland</option>"
       "<option value='CET-1CEST,M3.5.0,M10.5.0/3'>Central Europe</option><option value='EST5EDT,M3.2.0,M11.1.0'>US Eastern</option>"
       "<option value='PST8PDT,M3.2.0,M11.1.0'>US Pacific</option></datalist>";
  b += "<h2>Security</h2><label>Admin password for these pages and updates (optional)</label><input name=admin type=password placeholder='";
  b += S->adminPass.length() ? "(unchanged)" : "none";
  b += "'><button>Save</button></form>";
  if (mode != PORTAL_SETUP_AP)
    b += "<form method=post action='/reset' onsubmit=\"return confirm('Erase Wi-Fi, Spotify login and settings?')\"><button style='background:#b3261e'>Factory reset</button></form>";
  sendPage(mode == PORTAL_SETUP_AP ? "Set up your frame" : "Settings", b);
}

static void handleSave() {
  if (!authed()) return;
  String oldSsid = S->ssid, oldPass = S->pass, oldClient = S->clientId;
  S->ssid = server.arg("ssid");
  S->ssid.trim();
  if (server.arg("pass").length()) S->pass = server.arg("pass");
  else if (S->ssid != oldSsid) S->pass = "";  // new open network
  S->clientId = server.arg("client");
  S->clientId.trim();
  if (S->clientId != oldClient) {  // a different app needs a new login
    S->refreshToken = "";
    settingsSaveRefreshToken("");
  }
  S->showText = server.hasArg("text");
  S->themeOverride = constrain(server.arg("theme").toInt(), -1, THEME_COUNT - 1);
  S->sched.playingCapS = constrain(server.arg("cap").toInt(), 5, 60);
  S->sched.pausedS = constrain(server.arg("paused").toInt(), 30, 1800);
  S->sched.nightS = constrain(server.arg("night").toInt(), 60, 3600);
  S->sched.quietStartMin = parseHHMM(server.arg("qstart"), S->sched.quietStartMin);
  S->sched.quietEndMin = parseHHMM(server.arg("qend"), S->sched.quietEndMin);
  if (server.arg("tz").length()) S->tz = server.arg("tz");
  if (server.arg("admin").length()) S->adminPass = server.arg("admin");
  settingsSave(*S);
  settingsSaveLastAlbum("");  // redraw with the new look
  bool wifiChanged = S->ssid != oldSsid || S->pass != oldPass;
  if (mode == PORTAL_SETUP_AP || wifiChanged) {
    sendPage("Saved", "<p>The frame is restarting and joining <b>" + esc(S->ssid) + "</b>.</p>"
             "<p class=note>Switch your phone back to your home Wi-Fi. If Spotify isn't set up yet, the frame "
             "shows the next step on its screen in about a minute.</p>");
    restartPending = true;
    restartAt = millis() + 1500;
  } else {
    sendPage("Saved", "<p class=ok>Settings saved.</p><a class=btn href='/'>Back</a><a class=btn href='/done'>Finish and redraw</a>");
  }
}

static String buildAuthUrl() {
  if (verifier.isEmpty()) {
    char v[65];
    makeVerifier(v, esp_random);
    verifier = v;
    char st[17];
    for (int i = 0; i < 16; i++) st[i] = "abcdefghijklmnopqrstuvwxyz012345"[esp_random() & 31];
    st[16] = 0;
    oauthState = st;
  }
  char ch[44], cid[80], ru[120], sc[120];
  makeChallenge(verifier.c_str(), ch);
  urlEncode(S->clientId.c_str(), cid, sizeof(cid));
  urlEncode(SPOTIFY_REDIRECT_URI, ru, sizeof(ru));
  urlEncode(SPOTIFY_SCOPES, sc, sizeof(sc));
  return String("https://accounts.spotify.com/authorize?response_type=code&client_id=") + cid +
         "&scope=" + sc + "&redirect_uri=" + ru + "&code_challenge_method=S256&code_challenge=" + ch +
         "&state=" + oauthState;
}

static void pageSpotify() {
  if (!authed()) return;
  if (S->clientId.isEmpty()) {
    sendPage("Spotify", "<p>First enter your Spotify app's Client ID in <a href='/'>Settings</a>.</p>");
    return;
  }
  String b = "<p class=note>Two steps, once only. The frame then stays logged in.</p>";
  b += "<h2>1 &middot; Approve</h2><a class='btn green' href=\"" + esc(buildAuthUrl()) + "\" target=_blank rel=noopener>Log in with Spotify</a>";
  b += "<h2>2 &middot; Paste the address</h2><p class=note>After you approve, your browser lands on a page that "
       "won't load, at <code>127.0.0.1</code>. That's expected. Copy the whole address from the address bar, "
       "come back to this tab and paste it here.</p>";
  b += "<form method=post action='/spotify'><textarea name=url rows=4 placeholder='http://127.0.0.1:8888/callback?code=...'></textarea><button>Finish login</button></form>";
  sendPage("Log in to Spotify", b);
}

static String queryParam(const String& url, const char* key) {
  String k = String(key) + "=";
  int i = url.indexOf("?" + k);
  if (i < 0) i = url.indexOf("&" + k);
  if (i < 0) return url.startsWith(k) ? url.substring(k.length(), url.indexOf('&') < 0 ? url.length() : url.indexOf('&')) : "";
  i += k.length() + 1;
  int e = url.indexOf('&', i);
  return url.substring(i, e < 0 ? url.length() : e);
}

static void handleSpotifyPaste() {
  if (!authed()) return;
  String url = server.arg("url");
  url.trim();
  String err = queryParam(url, "error");
  if (err.length()) {
    sendPage("Not approved", "<p>Spotify said: <code>" + esc(err) + "</code></p><a class=btn href='/spotify'>Try again</a>");
    return;
  }
  String code = queryParam(url, "code");
  if (code.isEmpty() && url.indexOf('=') < 0 && url.length() > 30) code = url;  // just the code pasted
  String state = queryParam(url, "state");
  if (code.isEmpty()) {
    sendPage("Hmm", "<p>I couldn't find a code in that address. Paste the whole address, starting <code>http://127.0.0.1</code>.</p><a class=btn href='/spotify'>Back</a>");
    return;
  }
  if (state.length() && state != oauthState) {
    sendPage("Hmm", "<p>That address is from an older login attempt. Press the green button again.</p><a class=btn href='/spotify'>Back</a>");
    return;
  }
  String e;
  if (spotifyExchangeCode(*S, code, verifier, e)) {
    verifier = "";
    sendPage("You're in", "<p class=ok>Spotify is connected.</p><p class=note>The frame now goes back to showing "
             "what's playing. Play something and it appears within a few seconds (one e-ink refresh takes about 20 s).</p>");
    if (mode == PORTAL_SPOTIFY_LOGIN) { donePending = true; restartAt = millis() + 1500; }
  } else {
    sendPage("Login failed", "<p class=bad>" + esc(e) + "</p><p class=note>Check the Client ID and that the app's "
             "Redirect URI is exactly <code>" SPOTIFY_REDIRECT_URI "</code>. In Development Mode your Spotify "
             "account must be the app owner's (Premium) or added under User Management.</p><a class=btn href='/spotify'>Try again</a>");
    verifier = "";
  }
}

static void pageUpdate() {
  if (!authed()) return;
  String b = "<p class=note>Choose the <code>.bin</code> file exported from Arduino IDE "
             "(Sketch &rarr; Export Compiled Binary). Keep the frame powered until it restarts.</p>";
  b += "<form method=post action='/update' enctype='multipart/form-data'><input type=file name=fw accept='.bin'><button>Install update</button></form>";
  sendPage("Firmware update", b);
}

static void handleUpdateUpload() {
  if (mode == PORTAL_SETUP_AP || (!S->adminPass.isEmpty() && !server.authenticate("admin", S->adminPass.c_str()))) return;
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    otaError = "";
    Serial.printf("[ota] receiving %s\n", up.filename.c_str());
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) otaError = Update.errorString();
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (otaError.isEmpty() && Update.write(up.buf, up.currentSize) != up.currentSize) otaError = Update.errorString();
  } else if (up.status == UPLOAD_FILE_END) {
    if (otaError.isEmpty() && !Update.end(true)) otaError = Update.errorString();
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    otaError = "upload aborted";
  }
}

static void handleUpdateDone() {
  if (!authed()) return;
  if (otaError.isEmpty() && !Update.hasError()) {
    sendPage("Updated", "<p class=ok>New firmware installed. Restarting.</p>");
    restartPending = true;
    restartAt = millis() + 1500;
  } else {
    sendPage("Update failed", "<p class=bad>" + esc(otaError) + "</p><a class=btn href='/update'>Back</a>");
  }
}

static void captiveRedirect() {
  if (mode == PORTAL_SETUP_AP) {
    server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/", true);
    server.send(302, "text/plain", "");
  } else {
    server.send(404, "text/plain", "Not found");
  }
}

// ---------------------------------------------------------------- loop
PortalOutcome runPortal(PortalMode m, Settings& s) {
  S = &s;
  mode = m;
  restartPending = donePending = false;
  verifier = "";
  if (mode == PORTAL_SETUP_AP) {
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(SETUP_AP_NAME);
    delay(200);
    WiFi.scanNetworks(true);  // async; the list fills the form's suggestions
    dns.start(53, "*", WiFi.softAPIP());
    Serial.printf("[portal] setup hotspot %s at http://%s\n", SETUP_AP_NAME, WiFi.softAPIP().toString().c_str());
  } else {
    MDNS.begin(MDNS_HOSTNAME);
    MDNS.addService("http", "tcp", 80);
    ArduinoOTA.setHostname(MDNS_HOSTNAME);
    if (s.adminPass.length()) ArduinoOTA.setPassword(s.adminPass.c_str());
    ArduinoOTA.begin();
    Serial.printf("[portal] open http://%s.local or http://%s\n", MDNS_HOSTNAME, WiFi.localIP().toString().c_str());
  }
  server.on("/", HTTP_GET, pageSettings);
  server.on("/save", HTTP_POST, handleSave);
  server.on("/spotify", HTTP_GET, pageSpotify);
  server.on("/spotify", HTTP_POST, handleSpotifyPaste);
  server.on("/update", HTTP_GET, pageUpdate);
  server.on("/update", HTTP_POST, handleUpdateDone, handleUpdateUpload);
  server.on("/done", HTTP_GET, []() {
    if (!authed()) return;
    sendPage("Done", "<p>Back to showing what's playing.</p>");
    donePending = true;
    restartAt = millis() + 1000;
  });
  server.on("/reset", HTTP_POST, []() {
    if (!authed()) return;
    settingsFactoryReset();
    sendPage("Erased", "<p>Everything is erased. The frame restarts into setup.</p>");
    restartPending = true;
    restartAt = millis() + 1500;
  });
  // phones probe these to detect a captive portal
  server.on("/generate_204", captiveRedirect);
  server.on("/hotspot-detect.html", captiveRedirect);
  server.on("/connecttest.txt", captiveRedirect);
  server.onNotFound(captiveRedirect);
  server.begin();

  uint32_t t0 = millis();
  uint32_t timeout = mode == PORTAL_MAINTENANCE ? MAINTENANCE_TIMEOUT_MS : PORTAL_TIMEOUT_MS;
  bool checkWasUp = digitalRead(PIN_CHECK_NOW) == HIGH;
  PortalOutcome out = PORTAL_TIMEOUT;
  while (true) {
    if (mode == PORTAL_SETUP_AP) dns.processNextRequest();
    else ArduinoOTA.handle();
    server.handleClient();
    if ((restartPending || donePending) && (int32_t)(millis() - restartAt) >= 0) {
      out = restartPending ? PORTAL_RESTART : PORTAL_DONE;
      break;
    }
    if (millis() - t0 > timeout) break;
    // in maintenance, a press of CHECK NOW ends it
    bool up = digitalRead(PIN_CHECK_NOW) == HIGH;
    if (mode == PORTAL_MAINTENANCE && checkWasUp && !up) { out = PORTAL_DONE; break; }
    checkWasUp = up;
    delay(2);
  }
  server.stop();
  if (mode == PORTAL_SETUP_AP) { dns.stop(); WiFi.softAPdisconnect(true); }
  else { ArduinoOTA.end(); MDNS.end(); }
  return out;
}
