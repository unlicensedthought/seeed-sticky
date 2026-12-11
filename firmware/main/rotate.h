#pragma once

// Display rotation math, shared by the simulator's presenter and its tests.
// rot is degrees clockwise: 0, 90, 180, 270. Source is w x h.
namespace rotate {

inline void to_display(int rot, int sx, int sy, int w, int h, int* dx, int* dy) {
  if (rot == 0) {
    *dx = sx;
    *dy = sy;
  } else if (rot == 90) {
    *dx = h - 1 - sy;
    *dy = sx;
  } else if (rot == 180) {
    *dx = w - 1 - sx;
    *dy = h - 1 - sy;
  } else {
    *dx = sy;
    *dy = w - 1 - sx;
  }
}

inline void from_display(int rot, int dx, int dy, int w, int h, int* sx, int* sy) {
  if (rot == 0) {
    *sx = dx;
    *sy = dy;
  } else if (rot == 90) {
    *sx = dy;
    *sy = h - 1 - dx;
  } else if (rot == 180) {
    *sx = w - 1 - dx;
    *sy = h - 1 - dy;
  } else {
    *sx = w - 1 - dy;
    *sy = dx;
  }
}

}  // namespace rotate
