// topspin3 - the game's icon, made from the player's own default.xex (its title image).

#pragma once

#include <cstdint>
#include <filesystem>

namespace rex::ui {
class Window;
}

namespace ts3 {

// Where the icon is kept: topspin3_icon.png (the window) and topspin3_icon.ico (for a shortcut).
std::filesystem::path IconPath(const std::filesystem::path& user_data_root, const char* extension);

// Finds the title image (XDBF resource, namespace 2, id 0x8000: a PNG) in the loaded game image
// and writes both files when they're missing. Base: guest memory; the image is at 0x82000000.
bool SaveGameIcon(const uint8_t* base, const std::filesystem::path& user_data_root);

// A multi-size .ico (16..256 px, for the shortcuts) from the saved title image. False on failure.
bool WriteShortcutIcon(const std::filesystem::path& png_path, const std::filesystem::path& ico_path);

// Shows the saved icon on the window and the taskbar. Call on the UI thread.
void ApplyGameIcon(rex::ui::Window* window, const std::filesystem::path& user_data_root);

}  // namespace ts3
