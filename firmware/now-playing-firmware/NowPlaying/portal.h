// portal.h - the phone-friendly web pages.
//   Setup hotspot: Wi-Fi details, Spotify client ID, preferences.
//   On your home Wi-Fi (http://nowplaying.local): Spotify login, settings,
//   firmware updates over Wi-Fi.
#pragma once
#include "settings.h"

enum PortalMode { PORTAL_SETUP_AP, PORTAL_SPOTIFY_LOGIN, PORTAL_MAINTENANCE };
enum PortalOutcome { PORTAL_TIMEOUT, PORTAL_RESTART, PORTAL_DONE };

// Runs until the job is done, the timeout passes or (maintenance) CHECK NOW is pressed.
PortalOutcome runPortal(PortalMode mode, Settings& s);
