// spotify.h - talks to the Spotify Web API: login tokens, what's playing, cover download.
#pragma once
#include <Arduino.h>
#include "render.h"
#include "settings.h"

enum TokenResult { TOKEN_OK, TOKEN_NET_ERROR, TOKEN_LOGIN_NEEDED };

struct PlayerState {
  int httpStatus = 0;       // 200 playing/paused, 204 nothing, 429 rate limited, <0 network error
  bool hasItem = false;
  bool playing = false;
  int32_t progressMs = 0, durationMs = 0;
  uint32_t retryAfterS = 0;
  uint32_t fetchedAtMs = 0; // millis() when the answer arrived
  TrackInfo info;
};

// Makes sure there is a valid access token, refreshing it with the saved
// refresh token when needed (Spotify may hand back a new refresh token, which
// is saved).
TokenResult spotifyEnsureToken(Settings& s);
void spotifyForgetAccessToken();

// GET /me/player/currently-playing. Returns the HTTP status (or <0).
int spotifyCurrentlyPlaying(PlayerState& out);

// One-time login: swaps the code from the redirect for tokens (PKCE, no secret).
bool spotifyExchangeCode(Settings& s, const String& code, const String& verifier, String& err);

// Downloads a URL into a PSRAM buffer (caller frees). Returns bytes or 0.
size_t httpDownload(const char* url, uint8_t** out, size_t maxBytes);
