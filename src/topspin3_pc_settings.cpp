// topspin3 - PC SETTINGS: the port's settings, for the pages the game draws (see the header).

#include "topspin3_pc_settings.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <future>
#include <memory>
#include <mutex>
#include <string_view>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/ui/overlay/launcher_overlay.h>

namespace ts3 {

namespace {

std::mutex g_mutex;
rex::ui::SettingsModel* g_model = nullptr;  // used on the UI thread only
std::function<void(std::function<void()>)> g_run_in_ui;
std::filesystem::path g_settings_path;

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
};

const std::vector<CvarRow>& CvarRows() {
  static const std::vector<CvarRow> rows = {
      {"mnk_mode", "Keyboard controls", {{"Off", "false"}, {"On", "true"}}},
      {"ts3_menu_mouse", "Mouse in menus", {{"Off", "false"}, {"On", "true"}}},
      {"ts3_key_prompts", "Button pictures", {{"Device in use", "auto"}, {"Keys", "keyboard"}, {"Controller", "pad"}}},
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
  return a == b;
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
  for (const PageName& name : kPages) {
    PcPage page;
    page.title = name.title;
    for (const auto& row : rows) {
      if (row.page != name.model || row.choices.empty()) {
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
    if (!page.rows.empty()) {
      pages.push_back(std::move(page));
    }
  }
  PcPage keys;
  keys.title = kKeysTitle;
  for (const CvarRow& c : CvarRows()) {
    if (!rex::cvar::GetFlagInfo(c.cvar)) {
      continue;
    }
    PcRow r;
    r.key = c.cvar;
    r.label = ForGame(c.label);
    const std::string value = rex::cvar::GetFlagByName(c.cvar);
    for (size_t i = 0; i < c.choices.size(); ++i) {
      r.choices.push_back(ForGame(c.choices[i].first));
      if (SameValue(value, c.choices[i].second)) {
        r.index = int(i);
      }
    }
    keys.rows.push_back(std::move(r));
  }
  if (!keys.rows.empty()) {
    pages.push_back(std::move(keys));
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
  auto ok = std::make_shared<bool>(false);
  InUi([model, key, index, ok]() {
    *ok = model->Choose(key, index);
    if (*ok) {
      model->SaveAll();
    }
  });
  REXLOG_INFO("PC SETTINGS: {} = choice {}{}", key, index, *ok ? "" : " (not applied)");
  return *ok;
}

}  // namespace ts3
