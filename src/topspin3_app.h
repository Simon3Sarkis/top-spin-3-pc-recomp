// topspin3 - ReXGlue Recompiled Project
//
// The setup window before the first start (disc image, its check, shader preparation, settings),
// the portable path layout, and shaders built ahead of their first draw
// (topspin3_shader_prep.cpp: changes nothing the game sees).

#pragma once

#include <memory>
#include <optional>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/rex_app.h>
#include <rex/runtime.h>
#include <rex/ui/overlay/launcher_overlay.h>
#include <rex/ui/windowed_app_context.h>

#include "topspin3_icon.h"
#include "topspin3_launcher.h"
#include "topspin3_menu.h"
#include "topspin3_shader_prep.h"

REXCVAR_DECLARE(bool, launcher);

class TopSpin3App : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(rex::ui::WindowedAppContext& ctx) {
    return std::unique_ptr<TopSpin3App>(new TopSpin3App(ctx, "topspin3", topspin3_PPCImageConfig));
  }

  // The player's settings (topspin3.user.toml) sit on top of the shipped topspin3.toml; scripted
  // runs (tests, benchmarks) leave them out so they stay reproducible. The game location: the
  // command line or the settings, else a "game" folder or a disc image next to the exe. A
  // portable.txt beside the exe keeps saves and caches there too (an explicit user_data_root /
  // cache_root, as test runs pass, still wins).
  void OnConfigurePaths(rex::PathConfig& paths) override {
    const auto exe_dir = rex::filesystem::GetExecutableFolder();
    if (!ts3::IsScriptedRun()) {
      paths.config_path = ts3::UserSettingsPath();
      rex::cvar::LoadConfig(paths.config_path);
    }
    paths.game_data_root = ts3::FindGame(exe_dir);
    if (paths.game_data_root.empty()) paths.game_data_root = exe_dir / "game";
    if (std::filesystem::exists(exe_dir / "portable.txt")) {
      if (!rex::cvar::HasNonDefaultValue("user_data_root")) paths.user_data_root = exe_dir / "userdata";
      if (!rex::cvar::HasNonDefaultValue("cache_root")) paths.cache_root = paths.user_data_root / "cache";
    }
  }

  // The setup window: shown until the player turns it off (launcher=false, which Play saves after
  // the first setup), and always when there is no supported game, so the player can pick their
  // disc image. Scripted runs skip it.
  std::optional<rex::PathConfig> OnFinalizePaths(
      const rex::PathConfig& defaults, std::function<void(rex::PathConfig)> resume) override {
    // The game's icon, once a first start has made it from the player's default.xex.
    ts3::ApplyGameIcon(window(), defaults.user_data_root);
    const bool game_ok = ts3::CheckGame(defaults.game_data_root).ok;
    if (ts3::IsScriptedRun() || (game_ok && !REXCVAR_GET(launcher)) || !imgui_drawer()) {
      return defaults;
    }
    rex::ui::LauncherDialog::Options options;
    options.title = "Top Spin 3";
    options.subtitle = "PC port  |  in development";
    options.game_path = defaults.game_data_root;
    options.settings_path = ts3::UserSettingsPath();
    options.defaults_path = rex::filesystem::GetExecutableFolder() / "topspin3.toml";
    options.picker_hint =
        "Select your Top Spin 3 disc image (.iso), read as it is, or an extracted game folder.";
    // "Prepare shaders": this program again, without a window, on the same folders: every
    // shader and pipeline the recipe has, rebuilt from the player's files and built.
    options.build_shaders_args = [defaults](const std::filesystem::path& game) {
      return std::vector<std::string>{
          "--build_shaders=true", "--launcher=false",
          "--game_data_root=" + rex::path_to_utf8(game),
          "--user_data_root=" + rex::path_to_utf8(defaults.user_data_root),
          "--cache_root=" + rex::path_to_utf8(defaults.cache_root)};
    };
    // The setup flow: every shader prepared as soon as the disc checks out, then LAUNCH.
    options.shaders_ready = [cache = defaults.cache_root](const std::filesystem::path&) {
      return ts3::ShadersPrepared(cache);
    };
    // The build (this program again) also made the game's icon from the disc: show it now.
    options.shaders_built = [this, defaults](const std::filesystem::path&) {
      ts3::MarkShadersPrepared(defaults.cache_root);
      ts3::ApplyGameIcon(window(), defaults.user_data_root);
    };
    options.play_label = "LAUNCH";
    auto play = [this, defaults, resume](const std::filesystem::path& game) {
      rex::PathConfig paths = defaults;
      paths.game_data_root = game;
      // Set up: later starts go straight to the game (--launcher=true shows this window again).
      REXCVAR_SET(launcher, false);
      rex::cvar::SaveConfigValues(ts3::UserSettingsPath(), {"launcher"});
      // After the launcher's last frame: the runtime starts outside the UI drawer.
      app_context().CallInUIThreadDeferred([this, paths, resume]() {
        launcher_.reset();
        resume(paths);
      });
    };
    auto quit = [this]() {
      app_context().CallInUIThreadDeferred([this]() {
        launcher_.reset();
        app_context().QuitFromUIThread();
      });
    };
    launcher_ = std::make_unique<rex::ui::LauncherDialog>(imgui_drawer(), window(),
                                                          std::move(options), ts3::CheckGame,
                                                          std::move(play), std::move(quit));
    return std::nullopt;
  }

  // The main menu's PC SETTINGS row opens the settings pages (the setup window's, in its in-game
  // form) over the paused menu; EXIT GAME's Yes quits as the window's close does.
  void OpenPcSettings() {
    if (settings_ || !imgui_drawer()) {
      return;
    }
    rex::ui::LauncherDialog::Options options;
    options.title = "PC SETTINGS";
    options.subtitle = "Top Spin 3";
    options.settings_path = ts3::UserSettingsPath();
    options.defaults_path = rex::filesystem::GetExecutableFolder() / "topspin3.toml";
    options.in_game = true;
    options.in_game_note = "B: back to the main menu";
    auto close = [this](const std::filesystem::path&) {
      app_context().CallInUIThreadDeferred([this]() {
        settings_.reset();
        SetGuestInputBlocked(false);
      });
    };
    auto quit = [this]() {
      app_context().CallInUIThreadDeferred([this]() {
        settings_.reset();
        CloseGameWindow();
      });
    };
    SetGuestInputBlocked(true);
    settings_ = std::make_unique<rex::ui::LauncherDialog>(imgui_drawer(), window(),
                                                          std::move(options), ts3::CheckGame,
                                                          std::move(close), std::move(quit));
  }

  // As the window's close button (and the SDK's quit dialog): the game ends, the process exits.
  void CloseGameWindow() {
    if (window()) {
      window()->RequestClose();
    }
  }

  void OnPreLaunchModule() override {
    ts3::SetMenuActions({
        [this]() { app_context().CallInUIThreadDeferred([this]() { OpenPcSettings(); }); },
        [this]() { app_context().CallInUIThreadDeferred([this]() { CloseGameWindow(); }); },
    });
    ts3::PrepareShaders(runtime(), cache_root());
    if (ts3::SaveGameIcon(runtime()->virtual_membase(), user_data_root())) {
      ts3::ApplyGameIcon(window(), user_data_root());  // the UI thread; no window when building
    }
  }

 private:
  std::unique_ptr<rex::ui::LauncherDialog> launcher_;
  std::unique_ptr<rex::ui::LauncherDialog> settings_;  // PC SETTINGS from the main menu
};
