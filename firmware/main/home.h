#pragma once

#include "canvas.h"
#include "ui_state.h"

// First phosphene screen: a home that proves the ink pipeline on hardware and
// in the host simulator. Inputs come from UiState so both see the same layout.
void draw_home(Canvas& c, const UiState& s);
