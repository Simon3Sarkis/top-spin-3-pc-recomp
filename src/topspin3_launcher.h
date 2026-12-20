// topspin3 - setup: where the game is, the player's settings file, and the disc check.

#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include <rex/ui/overlay/launcher_overlay.h>

namespace ts3 {

// Where the player's settings and (Linux) the logs go: beside the exe on Windows; on Linux
// RECOMPLAUNCHER_DATA, else beside the program with portable.txt, else ~/.local/share/topspin3.
std::filesystem::path WritableFolder();
// topspin3.user.toml in WritableFolder(): the player's choices, never shipped in a release.
std::filesystem::path UserSettingsPath();
// Linux: logs in WritableFolder()/logs (log_file), unless portable or set on the command line. Called
// from OnConfigurePaths, before the SDK opens the log.
void PlaceLinuxLogs();

// Runs driven by an input script (tests, benchmarks) use the shipped settings only and no setup.
bool IsScriptedRun();

// Started by RecompLauncher (RECOMPLAUNCHER set; packaging/recomplauncher.json): the launcher checks and
// places the disc, keeps the saves and starts the game, so the setup window never copies the program,
// makes shortcuts or updates anything. Without the launcher's variables nothing changes.
bool UnderRecompLauncher();
// RECOMPLAUNCHER_DATA: the folder for everything the game writes (saves, profile, shader cache in its
// cache subfolder); it wins over portable.txt. Empty when not set.
std::filesystem::path RecompLauncherData();
// RECOMPLAUNCHER_MODE=bigpicture: full screen for this start (the player's window setting otherwise;
// a change in PC SETTINGS still wins). Called before the window exists.
void ApplyRecompLauncherMode();
// RECOMPLAUNCHER_PAD (xbox / playstation): with button pictures left on "device in use", the prompts
// start with that controller's buttons instead of key names, until a key is pressed. Logs the
// launcher's variables. Called once logging is up.
void ApplyRecompLauncherPad();

// The game location: game_data_root (command line or the player's settings), else an extracted
// game folder next to the exe ("game"), else a disc image next to the exe. Empty if none.
std::filesystem::path FindGame(const std::filesystem::path& exe_dir);

// The game's program (default.xex) from a disc image or an extracted folder; empty with *error set.
std::vector<uint8_t> ReadGameXex(const std::filesystem::path& path, std::string* error);

// Whether a disc image or extracted folder is a Top Spin 3 this port supports
// (config/supported-discs.json: default.xex size and SHA-1). Others are refused until checked.
rex::ui::LauncherDialog::GameCheck CheckGame(const std::filesystem::path& path);

}  // namespace ts3
