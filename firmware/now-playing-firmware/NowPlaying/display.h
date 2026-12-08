// display.h - sends a finished Canvas to the 13.3" Spectra 6 panel.
#pragma once
#include "canvas.h"
bool displayShow(Canvas& c);   // full refresh, ~20 s; returns false on a panel error
