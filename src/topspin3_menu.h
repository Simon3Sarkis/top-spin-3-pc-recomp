// topspin3 - the game's main menu rows PC SETTINGS and EXIT GAME (topspin3_menu.cpp).
#pragma once

#include <functional>

namespace ts3 {

// What the rows do on the host side. Called on a guest thread: hand the work to the UI thread.
struct MenuActions {
  std::function<void()> open_pc_settings;
  std::function<void()> quit_game;
};
void SetMenuActions(MenuActions actions);

}  // namespace ts3
