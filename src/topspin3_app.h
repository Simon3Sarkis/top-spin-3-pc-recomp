// topspin3 - ReXGlue Recompiled Project
//
// The setup window on the first start (topspin3_install: disc image, install folder, shaders,
// shortcuts), the portable path layout, the window's bare title, and shaders built ahead of their first draw
// (topspin3_shader_prep.cpp: changes nothing the game sees).

#pragma once

#include <cstdlib>
#include <memory>
#include <optional>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/rex_app.h>
#include <rex/runtime.h>
#include <rex/ui/overlay/launcher_overlay.h>
#include <rex/ui/overlay/pause_menu.h>
#include <rex/ui/windowed_app_context.h>

#include "topspin3_cursor.h"
#include "topspin3_icon.h"
#include "topspin3_install.h"
#include "topspin3_launcher.h"
#include "topspin3_menu.h"
#include "topspin3_mouse.h"
#include "topspin3_pc_settings.h"
#include "topspin3_overlay.h"
#include "topspin3_pause.h"
#include "topspin3_pause_style.h"
#include "topspin3_widescreen.h"
#include "topspin3_shader_prep.h"

class TopSpin3App : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(rex::ui::WindowedAppContext& ctx) {
    return std::unique_ptr<TopSpin3App>(new TopSpin3App(ctx, "topspin3", topspin3_PPCImageConfig));
  }

  // The player's settings (topspin3.user.toml) sit on top of the shipped topspin3.toml; scripted
  // runs (tests, benchmarks) leave them out so they stay reproducible. The game location: the
  // command line or the settings, else a "game" folder or a disc image next to the exe. A
  // portable.txt beside the exe (the setup writes one) keeps saves and caches there too (an explicit
  // user_data_root / cache_root, as test runs pass, still wins). Without a playable game, the setup
  // window (topspin3_install) runs first, before the game's window exists; closed, or the installed
  // copy started in this one's place, this process ends here. Started by RecompLauncher:
  // RECOMPLAUNCHER_DATA holds the saves and (its cache subfolder) the shaders, over portable.txt; the
  // setup window installs in place only, never copies the program or makes shortcuts; Big Picture
  // mode starts full screen (topspin3_launcher.h).
  void OnConfigurePaths(rex::PathConfig& paths) override {
    const auto exe_dir = rex::filesystem::GetExecutableFolder();
    if (!ts3::IsScriptedRun()) {
      paths.config_path = ts3::UserSettingsPath();
      rex::cvar::LoadConfig(paths.config_path);
    }
    ts3::ApplyRecompLauncherMode();
    ts3::PlaceLinuxLogs();
    paths.game_data_root = ts3::FindGame(exe_dir);
    PortablePaths(exe_dir, paths);
    if (!ts3::RunSetup(exe_dir, paths.cache_root, ts3::IsScriptedRun(), &paths.game_data_root)) {
      std::exit(0);
    }
    if (paths.game_data_root.empty()) paths.game_data_root = exe_dir / "game";
    PortablePaths(exe_dir, paths);
  }

  // Just the game's name: no version, build or other numbers (the owner's ask).
  std::string GetWindowTitle() const override { return "Top Spin 3"; }

  // No window before the game any more (the owner's ask: settings live in PC SETTINGS; the setup
  // window asks for the disc). Logs which game it runs from.
  std::optional<rex::PathConfig> OnFinalizePaths(
      const rex::PathConfig& defaults, std::function<void(rex::PathConfig)>) override {
    // The game's icon, once the setup (or a first start) has made it from the player's default.xex.
    ts3::ApplyGameIcon(window(), defaults.user_data_root);
    REXLOG_INFO("Setup: game {} - {}", rex::path_to_utf8(defaults.game_data_root),
                ts3::CheckGame(defaults.game_data_root).message);
    return defaults;
  }

  // As the window's close button (and the SDK's quit dialog): the game ends, the process exits.
  void CloseGameWindow() {
    if (window()) {
      window()->RequestClose();
    }
  }

  // The settings model behind the game-drawn PC SETTINGS pages.
  void CreatePcSettingsModel() {
    if (!window()) {
      return;
    }
    rex::ui::SettingsModel::Config config;
    config.settings_path = ts3::UserSettingsPath();
    config.defaults_path = rex::filesystem::GetExecutableFolder() / "topspin3.toml";
    config.in_game = true;
    // A new render scale applies at once: the GPU's host state is rebuilt with it (SDK
    // RequestContextReset; the game's own 720p / 1080p mode still waits for the next start).
    config.reset_gpu_context = [this]() {
      return runtime() && runtime()->graphics_system() &&
             runtime()->graphics_system()->RequestContextReset();
    };
    // A new picture shape applies at once too: the wide-picture settings, then (when the X render
    // scale changes) the GPU state rebuilt as for the render scale.
    config.apply_aspect_ratio = [this]() {
      const std::string factor = rex::cvar::GetFlagByName("draw_resolution_scale_x_factor");
      ts3::ApplyWideScreenSettings();
      if (rex::cvar::GetFlagByName("draw_resolution_scale_x_factor") != factor && runtime() &&
          runtime()->graphics_system()) {
        runtime()->graphics_system()->RequestContextReset();
      }
    };
    config.aspect_values = {"16:9", "auto", "16:10", "21:9", "32:9"};
    config.aspect_label = "Picture shape";
    config.aspect_help = ts3::kPictureShapeHelp;
    pc_model_ = std::make_unique<rex::ui::SettingsModel>(window(), std::move(config));
    ts3::SetPcSettingsModel(
        pc_model_.get(),
        [this](std::function<void()> task) { app_context().CallInUIThreadDeferred(std::move(task)); },
        ts3::UserSettingsPath());
  }

  // The pause menu, drawn by the port over the paused match (topspin3_pause.cpp opens it).
  void CreatePauseMenu() {
    if (!window() || !imgui_drawer() || !pc_model_) {
      return;
    }
    rex::ui::PauseMenuConfig config;
    config.style = pause_styles::top_spin_3::MakePauseMenuStyle();
    config.texts = ts3::PauseMenuWords();
    config.settings = rex::ui::MakePauseMenuSettings(pc_model_.get(), ts3::PauseMenuSettingsExtras());
    ConnectPauseMenu(config);
    ts3::SetPauseMenu(std::make_unique<rex::ui::PauseMenu>(imgui_drawer(), window(), std::move(config)));
  }

  void OnPreLaunchModule() override {
    ts3::ApplyRecompLauncherPad();
    // PC SETTINGS, drawn by the game (topspin3_menu.cpp): the setup window's settings, used on the UI
    // thread (this one).
    if (!pc_model_) {
      CreatePcSettingsModel();
    }
    ts3::SetMenuActions({
        [this]() { app_context().CallInUIThreadDeferred([this]() { CloseGameWindow(); }); },
    });
    // The cursor in the menus' style, up only while a menu is and the mouse was used last.
    if (window()) {
      window()->SetMenuCursor(ts3::MakeMenuCursor());
      ts3::SetMenuCursorSwitch([this](bool show) {
        app_context().CallInUIThreadDeferred([this, show]() {
          if (window()) {
            window()->SetCursorVisibility(show ? rex::ui::Window::CursorVisibility::kVisible
                                               : rex::ui::Window::CursorVisibility::kHidden);
          }
        });
      });
    }
    // Real frames only: no in-between pictures, whatever an older settings file says.
    if (rex::cvar::GetFlagByName("frame_interpolation") != "false") {
      REXLOG_INFO("Frame interpolation is no longer offered: off");
      rex::cvar::SetFlagByName("frame_interpolation", "false");
    }
    ts3::SetupPerfOverlay(runtime());
    CreatePauseMenu();
    // Wide pictures: the cameras' aspect in the loaded image, the GPU's 2D and display settings; the
    // GPU state is rebuilt once for the X render scale.
    ts3::PinVideoMode();
    ts3::SetWideScreenBase(runtime()->virtual_membase());
    if (ts3::ApplyWideScreenSettings() && runtime()->graphics_system()) {
      runtime()->graphics_system()->RequestContextReset();
    }
    ts3::PrepareShaders(runtime(), cache_root());
    if (ts3::SaveGameIcon(runtime()->virtual_membase(), user_data_root())) {
      ts3::ApplyGameIcon(window(), user_data_root());  // the UI thread; no window when building
    }
  }

  void OnShutdown() override {
    ts3::TakePauseMenu().reset();
    ts3::SetPcSettingsModel(nullptr, {}, {});
    pc_model_.reset();
  }

 private:
  static void PortablePaths(const std::filesystem::path& exe_dir, rex::PathConfig& paths) {
    std::filesystem::path data = ts3::RecompLauncherData();
    if (data.empty() && std::filesystem::exists(exe_dir / "portable.txt")) {
      data = exe_dir / "userdata";
    }
    if (!data.empty()) {
      if (!rex::cvar::HasNonDefaultValue("user_data_root")) paths.user_data_root = data;
      if (!rex::cvar::HasNonDefaultValue("cache_root")) paths.cache_root = paths.user_data_root / "cache";
    }
  }

  std::unique_ptr<rex::ui::SettingsModel> pc_model_;   // PC SETTINGS' values
};
