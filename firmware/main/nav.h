#pragma once

// Pure navigation math for the simulator, so it can be tested apart from SDL.
namespace nav {

inline int up(int menu) { return (menu + 2) % 3; }
inline int down(int menu) { return (menu + 1) % 3; }

// On home, OK opens the selected item (screens 1..3); elsewhere it goes home.
inline int activate(int screen, int menu) { return screen == 0 ? menu + 1 : 0; }

inline int back(int /*screen*/) { return 0; }

}  // namespace nav
