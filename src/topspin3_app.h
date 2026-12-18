// topspin3 - ReXGlue Recompiled Project
//
// Stage A (1:1): the portable path layout, and shaders built ahead of their first draw
// (topspin3_shader_prep.cpp: changes nothing the game sees).

#pragma once

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/rex_app.h>

#include "topspin3_shader_prep.h"

class TopSpin3App : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(rex::ui::WindowedAppContext& ctx) {
    return std::unique_ptr<TopSpin3App>(new TopSpin3App(ctx, "topspin3", topspin3_PPCImageConfig));
  }

  // Portable layout: a relative (or missing) game_data_root resolves next to the exe instead of
  // the working directory; a portable.txt beside the exe keeps saves and caches there too (an
  // explicit user_data_root / cache_root, as test runs pass, still wins).
  void OnConfigurePaths(rex::PathConfig& paths) override {
    const auto exe_dir = rex::filesystem::GetExecutableFolder();
    if (paths.game_data_root.empty()) paths.game_data_root = exe_dir / "game";
    if (paths.game_data_root.is_relative()) paths.game_data_root = exe_dir / paths.game_data_root;
    if (std::filesystem::exists(exe_dir / "portable.txt")) {
      if (!rex::cvar::HasNonDefaultValue("user_data_root")) paths.user_data_root = exe_dir / "userdata";
      if (!rex::cvar::HasNonDefaultValue("cache_root")) paths.cache_root = paths.user_data_root / "cache";
    }
  }

  void OnPreLaunchModule() override { ts3::PreparePipelineRecipe(runtime(), cache_root()); }
};
