// topspin3 - PC SETTINGS: the port's settings, for the pages the game draws (see the header).

#include "topspin3_pc_settings.h"
#include "topspin3_launcher.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <chrono>
#include <fstream>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <string_view>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/ui/overlay/launcher_overlay.h>
#include <rex/ui/overlay/pause_menu.h>

namespace ts3 {

namespace {

std::mutex g_mutex;
rex::ui::SettingsModel* g_model = nullptr;  // used on the UI thread only
std::function<void(std::function<void()>)> g_run_in_ui;
std::filesystem::path g_settings_path;
// While a page is open the changes are held (HoldChanges): the model keeps its own; the port's cvar
// rows keep theirs here, by cvar, until Apply.
bool g_hold = false;
std::map<std::string, std::string> g_cvar_pending;

// Runs `task` on the UI thread and waits for it (a second at most: the game never hangs on it).
bool InUi(std::function<void()> task) {
  std::function<void(std::function<void()>)> run;
  {
    std::lock_guard lock(g_mutex);
    run = g_run_in_ui;
  }
  if (!run) {
    return false;
  }
  auto done = std::make_shared<std::promise<void>>();
  auto future = done->get_future();
  run([task = std::move(task), done]() {
    task();
    done->set_value();
  });
  if (future.wait_for(std::chrono::seconds(1)) != std::future_status::ready) {
    REXLOG_WARN("PC SETTINGS: the UI thread didn't answer in time");
    return false;
  }
  return true;
}

rex::ui::SettingsModel* Model() {
  std::lock_guard lock(g_mutex);
  return g_model;
}

// The game's font, in capitals: printable ASCII without " \ ` | ~ (as its own English text).
std::string ForGame(std::string_view text) {
  std::string out;
  for (unsigned char c : text) {
    const bool ok = c >= 32 && c < 127 && !std::string_view("\"\\`|~").contains(char(c));
    out += ok ? char(std::toupper(c)) : '?';
  }
  return out;
}

// The model's pages, in the order shown, and their titles.
struct PageName {
  const char* model;
  const char* title;
};
constexpr PageName kPages[] = {
    {"Display", "DISPLAY"},   {"Graphics", "GRAPHICS"},     {"Performance", "PERFORMANCE"},
    {"Audio", "AUDIO"},       {"Controller", "CONTROLLER"},
};
constexpr const char* kKeysTitle = "KEYBOARD AND MOUSE";

// The port's own rows (KEYBOARD AND MOUSE): a cvar and the values its choices stand for.
struct CvarRow {
  const char* cvar;
  const char* label;
  std::vector<std::pair<const char*, const char*>> choices;  // {shown, cvar value}
  const char* page = nullptr;  // a model page ("Performance"), or KEYBOARD AND MOUSE
};

const std::vector<CvarRow>& CvarRows() {
  static const std::vector<CvarRow> rows = {
      {"mnk_mode", "Keyboard controls", {{"Off", "false"}, {"On", "true"}}},
      {"ts3_menu_mouse", "Mouse in menus", {{"Off", "false"}, {"On", "true"}}},
      {"menu_cursor", "Game cursor", {{"Off", "false"}, {"On", "true"}}},
      {"menu_cursor_scale", "Cursor size", {{"Small", "0.75"}, {"Normal", "1.00"}, {"Large", "1.50"}}},
      {"ts3_key_prompts", "Button pictures", {{"Device in use", "auto"}, {"Keys", "keyboard"}, {"Xbox", "pad"}, {"PlayStation", "playstation"}, {"Switch", "nintendo"}}},
  };
  return rows;
}

bool SameValue(std::string a, std::string b) {
  auto norm = [](std::string& s) {
    for (char& c : s) {
      c = char(std::tolower(static_cast<unsigned char>(c)));
    }
    if (s == "1") s = "true";
    if (s == "0") s = "false";
  };
  norm(a);
  norm(b);
  if (a == b) {
    return true;
  }
  // Numbers: "1.0" is "1.000000".
  char *end_a = nullptr, *end_b = nullptr;
  const double x = std::strtod(a.c_str(), &end_a), y = std::strtod(b.c_str(), &end_b);
  return end_a != a.c_str() && end_b != b.c_str() && !*end_a && !*end_b && std::fabs(x - y) < 1e-4;
}

std::vector<rex::ui::SettingsModel::Row> ModelRows() {
  std::vector<rex::ui::SettingsModel::Row> rows;
  if (rex::ui::SettingsModel* model = Model()) {
    auto result = std::make_shared<std::vector<rex::ui::SettingsModel::Row>>();
    if (InUi([model, result]() { *result = model->Rows(); })) {
      rows = std::move(*result);
    }
  }
  return rows;
}

// Shorter labels where the model's would not fit the game's label column.
std::string LabelFor(const rex::ui::SettingsModel::Row& row) {
  if (row.key == "resolution") return "Internal resolution";
  if (row.key == "hd_haptics") return "DualSense haptics";
  return row.label;
}

}  // namespace

void SetPcSettingsModel(rex::ui::SettingsModel* model,
                        std::function<void(std::function<void()>)> run_in_ui,
                        std::filesystem::path settings_path) {
  std::lock_guard lock(g_mutex);
  g_model = model;
  g_run_in_ui = std::move(run_in_ui);
  g_settings_path = std::move(settings_path);
}

std::vector<PcPage> PcPages() {
  std::vector<PcPage> pages;
  const auto rows = ModelRows();
  auto add_cvar_row = [](PcPage& page, const CvarRow& c) {
    if (!rex::cvar::GetFlagInfo(c.cvar)) {
      return;
    }
    PcRow r;
    r.key = c.cvar;
    r.label = ForGame(c.label);
    std::string value = rex::cvar::GetFlagByName(c.cvar);
    {
      std::lock_guard lock(g_mutex);
      if (auto it = g_cvar_pending.find(c.cvar); it != g_cvar_pending.end()) {
        value = it->second;
      }
    }
    for (size_t i = 0; i < c.choices.size(); ++i) {
      r.choices.push_back(ForGame(c.choices[i].first));
      if (SameValue(value, c.choices[i].second)) {
        r.index = int(i);
      }
    }
    page.rows.push_back(std::move(r));
  };
  for (const PageName& name : kPages) {
    PcPage page;
    page.title = name.title;
    for (const auto& row : rows) {
      // anti_aliasing (the present pass's FXAA) is left out: the owner asked for MSAA levels instead,
      // and the game's own MSAA (guest 2x for the 3D scene) is fixed by the guest render targets.
      // frame_rate too: above 60 the match only plays fast (NOTES 23, 56), so there is no choice to offer yet.
      if (row.page != name.model || row.choices.empty() || row.key == "frame_rate" ||
          row.key == "anti_aliasing") {
        continue;
      }
      PcRow r;
      r.key = row.key;
      r.label = ForGame(LabelFor(row));
      for (const std::string& c : row.choices) {
        r.choices.push_back(ForGame(c));
      }
      r.index = std::clamp(row.index, 0, int(r.choices.size()) - 1);
      r.restart = row.restart;
      page.rows.push_back(std::move(r));
    }
    if (std::string_view(name.model) == "Display") {
      // Keep the performance overlay within the four rows shown without scrolling.
      for (size_t i = 0; i < page.rows.size(); ++i) {
        if (page.rows[i].key == "fps_counter" && i > 3) {
          PcRow row = std::move(page.rows[i]);
          page.rows.erase(page.rows.begin() + i);
          page.rows.insert(page.rows.begin() + 3, std::move(row));
          break;
        }
      }
    }
    for (const CvarRow& c : CvarRows()) {
      if (c.page && std::string_view(c.page) == name.model) {
        add_cvar_row(page, c);
      }
    }
    if (!page.rows.empty()) {
      pages.push_back(std::move(page));
    }
  }
  PcPage keys;
  keys.title = kKeysTitle;
  for (const CvarRow& c : CvarRows()) {
    if (!c.page) {
      add_cvar_row(keys, c);
    }
  }
  if (!keys.rows.empty()) {
    pages.push_back(std::move(keys));
  }
  // The rows that still wait for the next start, logged when they change.
  std::string restart;
  for (const PcPage& page : pages) {
    for (const PcRow& row : page.rows) {
      if (row.restart) {
        restart += (restart.empty() ? "" : ", ") + row.key;
      }
    }
  }
  static std::string logged = "-";
  if (restart != logged) {
    logged = restart;
    REXLOG_INFO("PC SETTINGS: rows that apply at the next start: {}", restart.empty() ? "none" : restart);
  }
  return pages;
}

bool PcChoose(const std::string& key, int index) {
  for (const CvarRow& c : CvarRows()) {
    if (key != c.cvar) {
      continue;
    }
    if (index < 0 || index >= int(c.choices.size())) {
      return false;
    }
    {
      std::lock_guard lock(g_mutex);
      if (g_hold) {
        if (SameValue(rex::cvar::GetFlagByName(c.cvar), c.choices[index].second)) {
          g_cvar_pending.erase(c.cvar);
        } else {
          g_cvar_pending[c.cvar] = c.choices[index].second;
        }
        REXLOG_INFO("PC SETTINGS: {} = {} (held)", key, c.choices[index].second);
        return true;
      }
    }
    rex::cvar::SetFlagByName(c.cvar, c.choices[index].second);
    std::filesystem::path path;
    {
      std::lock_guard lock(g_mutex);
      path = g_settings_path;
    }
    if (!path.empty()) {
      const std::vector<std::string_view> names = {c.cvar};
      rex::cvar::SaveConfigValues(path, names);
    }
    REXLOG_INFO("PC SETTINGS: {} = {}", key, c.choices[index].second);
    return true;
  }
  rex::ui::SettingsModel* model = Model();
  if (!model) {
    return false;
  }
  bool hold;
  {
    std::lock_guard lock(g_mutex);
    hold = g_hold;
  }
  auto ok = std::make_shared<bool>(false);
  InUi([model, key, index, ok, hold]() {
    *ok = model->Choose(key, index);
    if (*ok && !hold) {
      model->SaveAll();
    }
  });
  REXLOG_INFO("PC SETTINGS: {} = choice {}{}", key, index, !*ok ? " (no such row)" : hold ? " (held)" : "");
  return *ok;
}

namespace {

// The held cvar rows set and saved (Apply), or dropped (No on leaving).
void ApplyCvarPending() {
  std::map<std::string, std::string> pending;
  std::filesystem::path path;
  {
    std::lock_guard lock(g_mutex);
    pending.swap(g_cvar_pending);
    path = g_settings_path;
  }
  std::vector<std::string_view> names;
  for (const auto& [cvar, value] : pending) {
    rex::cvar::SetFlagByName(cvar, value);
    names.push_back(cvar);
    REXLOG_INFO("PC SETTINGS: {} = {}", cvar, value);
  }
  if (!names.empty() && !path.empty()) {
    rex::cvar::SaveConfigValues(path, names);
  }
}

// A cvar's default as the shipped settings file sets it (topspin3.toml beside the game: `name = value`),
// else the code's.
std::string ShippedDefault(const char* cvar) {
  std::ifstream file(rex::filesystem::GetExecutableFolder() / "topspin3.toml");
  const std::string name = cvar;
  for (std::string line; std::getline(file, line);) {
    if (line.rfind(name, 0) != 0) {
      continue;
    }
    size_t at = name.size();
    while (at < line.size() && line[at] == ' ') ++at;
    if (at >= line.size() || line[at] != '=') {
      continue;
    }
    std::string value = line.substr(at + 1);
    if (const size_t hash = value.find('#'); hash != std::string::npos) value.resize(hash);
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.front()))) value.erase(0, 1);
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.back()))) value.pop_back();
    if (value.size() >= 2 && (value.front() == '\'' || value.front() == '"')) {
      value = value.substr(1, value.size() - 2);
    }
    return value;
  }
  const auto* info = rex::cvar::GetFlagInfo(cvar);
  return info ? info->default_value : std::string();
}

}  // namespace

void PcHold(bool hold) {
  {
    std::lock_guard lock(g_mutex);
    if (g_hold == hold) {
      return;
    }
    g_hold = hold;
    if (!hold) {
      g_cvar_pending.clear();
    }
  }
  if (rex::ui::SettingsModel* model = Model()) {
    InUi([model, hold]() { model->HoldChanges(hold); });
  }
  REXLOG_INFO("PC SETTINGS: changes {}", hold ? "held until Apply" : "no longer held");
}

bool PcHasPending() {
  {
    std::lock_guard lock(g_mutex);
    if (!g_cvar_pending.empty()) {
      return true;
    }
  }
  auto pending = std::make_shared<bool>(false);
  if (rex::ui::SettingsModel* model = Model()) {
    InUi([model, pending]() { *pending = model->HasPendingChanges(); });
  }
  return *pending;
}

void PcApply() {
  if (rex::ui::SettingsModel* model = Model()) {
    InUi([model]() { model->ApplyChanges(); });
  }
  ApplyCvarPending();
  REXLOG_INFO("PC SETTINGS: changes applied and saved");
}

void PcRevert() {
  if (rex::ui::SettingsModel* model = Model()) {
    InUi([model]() { model->RevertChanges(); });
  }
  {
    std::lock_guard lock(g_mutex);
    g_cvar_pending.clear();
  }
  REXLOG_INFO("PC SETTINGS: changes put back");
}

void PcRestoreDefaults() {
  if (rex::ui::SettingsModel* model = Model()) {
    InUi([model]() {
      model->RestoreDefaults();
      model->ApplyChanges();
    });
  }
  {
    std::lock_guard lock(g_mutex);
    g_cvar_pending.clear();
    for (const CvarRow& c : CvarRows()) {
      if (rex::cvar::GetFlagInfo(c.cvar)) {
        g_cvar_pending[c.cvar] = ShippedDefault(c.cvar);
      }
    }
  }
  ApplyCvarPending();
  REXLOG_INFO("PC SETTINGS: defaults restored and saved");
}

rex::ui::PauseMenuExtras PauseMenuSettingsExtras() {
  rex::ui::PauseMenuExtras extras;
  static const std::map<std::string, const char*> help = {
      {"mnk_mode", "Play with the keyboard as well as a controller."},
      {"ts3_menu_mouse", "Point at a row in the game's own menus to go there, click to pick it."},
      {"menu_cursor", "A cursor in the menus' own style instead of the Windows one."},
      {"menu_cursor_scale", "How large the cursor is."},
      {"ts3_key_prompts", "Which buttons the game's prompts show."},
  };
  for (const CvarRow& c : CvarRows()) {
    rex::ui::PauseMenuExtras::CvarRow row;
    row.cvar = c.cvar;
    row.page = c.page ? c.page : "Controls";
    row.label = c.label;
    if (const auto it = help.find(c.cvar); it != help.end()) {
      row.help = it->second;
    }
    for (const auto& [shown, value] : c.choices) {
      row.choices.push_back(shown);
      row.values.push_back(value);
    }
    extras.rows.push_back(std::move(row));
  }
  extras.keys = {
      {"Move up", "keybind_lstick_up"},
      {"Move down", "keybind_lstick_down"},
      {"Move left", "keybind_lstick_left"},
      {"Move right", "keybind_lstick_right"},
      {"Flat shot (A)", "keybind_a"},
      {"Topspin shot (B)", "keybind_b"},
      {"Slice (X)", "keybind_x"},
      {"Lob (Y)", "keybind_y"},
      {"Accuracy risk shot (LT)", "keybind_left_trigger"},
      {"Power risk shot (RT)", "keybind_right_trigger"},
      {"Right stick up", "keybind_rstick_up"},
      {"Right stick down", "keybind_rstick_down"},
      {"Right stick left", "keybind_rstick_left"},
      {"Right stick right", "keybind_rstick_right"},
      {"LB", "keybind_left_shoulder"},
      {"RB", "keybind_right_shoulder"},
      {"Pause", "keybind_start"},
      {"Back button", "keybind_back"},
  };
  // Left out of the game-drawn pages too (see PcPages).
  extras.hide = {"frame_rate", "anti_aliasing"};
  extras.settings_path = UserSettingsPath();
  extras.defaults_path = rex::filesystem::GetExecutableFolder() / "topspin3.toml";
  return extras;
}

}  // namespace ts3
