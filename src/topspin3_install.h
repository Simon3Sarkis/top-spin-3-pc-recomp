// topspin3 - setup: the small install window on the first start (Windows), the shortcut icon from the
// player's own game, and the driver-change check. See topspin3_install.cpp.
#pragma once

#include <filesystem>

namespace ts3 {

// Called in OnConfigurePaths, before the game's window exists. Without a playable game (or after a port
// update whose shaders have to be prepared again, or on a new graphics card or driver) the setup window
// runs. Returns true when this process goes on into the game (*game_path may be updated), false when it
// should end (setup closed, or the installed copy was started in this one's place). Scripted runs and the
// setup's own child runs never show the first-start window.
bool RunSetup(const std::filesystem::path& exe_dir, const std::filesystem::path& cache_root, bool scripted,
              std::filesystem::path* game_path);

}  // namespace ts3
