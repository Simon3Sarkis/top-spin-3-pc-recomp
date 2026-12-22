// topspin3 - the port's pause menu (topspin3_pause.cpp) in place of the game's.
#pragma once

#include <memory>

#include <rex/types.h>

struct PPCContext;

namespace rex::ui {
class PauseMenu;
struct PauseMenuTexts;
}

namespace ts3 {

// UI thread. The menu the pause scenes open; Take gives it back (to destroy on the UI thread): after that the
// game shows its own pause menu again.
void SetPauseMenu(std::unique_ptr<rex::ui::PauseMenu> menu);
std::unique_ptr<rex::ui::PauseMenu> TakePauseMenu();

// The menu's own words in the game's language.
rex::ui::PauseMenuTexts PauseMenuWords();

// Whether the port's menu is on screen and takes the input (any thread).
bool PauseMenuOpen();

// Whether this scene is a pause menu the port's stands in for. Any thread.
bool ReplacesPauseScene(const char* name);

// From the UI hooks (topspin3_menu.cpp), on the game's UI thread: a scene came up / went away, and what the
// port's Lua printed after "ts3:pause ".
void OnPauseSceneActivated(uint8_t* base, uint32_t scene, const char* name);
void OnPauseSceneDeactivated(uint32_t scene);
void OnPauseLua(const char* text);

}  // namespace ts3
