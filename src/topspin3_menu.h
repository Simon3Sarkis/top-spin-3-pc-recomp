// topspin3 - the game's main menu rows PC SETTINGS and EXIT GAME (topspin3_menu.cpp).
#pragma once

#include <cstdint>
#include <functional>
#include <string>

struct PPCContext;

namespace ts3 {

// What the rows do on the host side. Called on a guest thread: hand the work to the UI thread.
struct MenuActions {
  std::function<void()> quit_game;
};
void SetMenuActions(MenuActions actions);
// The quit action, from the port's pause menu. Any thread.
void QuitGame();

// Runs `code` in the UI's Lua state, on the game's UI thread. 0 = ran.
uint32_t RunUiLua(PPCContext& ctx, uint8_t* base, const std::string& code);

}  // namespace ts3
