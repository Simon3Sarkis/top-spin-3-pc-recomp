// topspin3 - setup: where the game is, the player's settings file, and the disc check.

#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include <rex/ui/overlay/launcher_overlay.h>

namespace ts3 {

// topspin3.user.toml next to the exe: the player's choices, never shipped in a release.
std::filesystem::path UserSettingsPath();

// Runs driven by an input script (tests, benchmarks) use the shipped settings only and no setup.
bool IsScriptedRun();

// The game location: game_data_root (command line or the player's settings), else an extracted
// game folder next to the exe ("game"), else a disc image next to the exe. Empty if none.
std::filesystem::path FindGame(const std::filesystem::path& exe_dir);

// The game's program (default.xex) from a disc image or an extracted folder; empty with *error set.
std::vector<uint8_t> ReadGameXex(const std::filesystem::path& path, std::string* error);

// Whether a disc image or extracted folder is a Top Spin 3 this port supports
// (config/supported-discs.json: default.xex size and SHA-1). Others are refused until checked.
rex::ui::LauncherDialog::GameCheck CheckGame(const std::filesystem::path& path);

}  // namespace ts3
