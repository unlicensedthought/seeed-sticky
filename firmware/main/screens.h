#pragma once

#include "canvas.h"
#include "ui_state.h"

// Screen registry for the host preview/simulator. Add a screen here and every
// host front-end can cycle through it.
namespace screens {

inline int count() { return 4; }

inline const char* name(int index) {
  static const char* kNames[] = {"home", "library", "reader", "settings"};
  return (index >= 0 && index < count()) ? kNames[index] : "?";
}

void draw(int index, Canvas& c, const UiState& s);

}  // namespace screens
