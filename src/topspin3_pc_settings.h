// topspin3 - PC SETTINGS: the port's settings, for the pages the game draws (topspin3_menu.cpp).
//
// The rows come from the SDK's settings model (the same settings the setup window had), used on the
// UI thread only, plus the port's own keyboard and mouse switches. Texts are in the game's capitals,
// with only characters its own text uses.
#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace rex::ui {
class SettingsModel;
struct PauseMenuExtras;
}

namespace ts3 {

struct PcRow {
  std::string key;  // the settings model's key, or the port's cvar
  std::string label;
  std::vector<std::string> choices;
  int index = 0;
  bool restart = false;  // applies the next time the game starts
};

struct PcPage {
  std::string title;  // DISPLAY, GRAPHICS ...
  std::vector<PcRow> rows;
};

// The settings model and how to run a task on the UI thread. Set once the window is up; nullptr to
// clear before the model goes.
void SetPcSettingsModel(rex::ui::SettingsModel* model,
                        std::function<void(std::function<void()>)> run_in_ui,
                        std::filesystem::path settings_path);

// The pages, as the settings are now. Pages without rows are left out.
std::vector<PcPage> PcPages();

// Picks choice `index` of row `key` (applied as the model does: now, or at the next start) and saves
// it; held instead while PcHold(true). False if there is no such row.
bool PcChoose(const std::string& key, int index);

// Pending changes, while a page is open (the settings model's HoldChanges): a choice is only shown
// (PcPages) until PcApply applies every held choice, live where it can be, and saves them; PcRevert
// drops them. PcRestoreDefaults: every PC setting back to its default, applied and saved.
void PcHold(bool hold);
bool PcHasPending();
void PcApply();
void PcRevert();
void PcRestoreDefaults();

// The same settings for the port's pause menu: the port's own rows, the keys page, the rows left out.
rex::ui::PauseMenuExtras PauseMenuSettingsExtras();

}  // namespace ts3
