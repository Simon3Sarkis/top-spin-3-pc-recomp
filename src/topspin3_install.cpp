// topspin3 - setup: a small install window on the first start, as a PC game's setup (Windows).
//
// The owner's ask (2026-12-18 evening): no configuration window before the game; the settings live in PC
// SETTINGS. The first start shows a small window (SDK rex/ui/native_setup.h, taken from Forza 3) that asks
// for the disc image and where to install, checks the disc's game program (default.xex: size and SHA-1, so
// any good dump of the same disc is taken and another game or version is refused before anything is
// copied), then: copies the port's files there, extracts the disc into game\, prepares every shader (the
// installed exe once more, headless, with a progress file; that run also saves the game's own title image
// from its default.xex), makes the shortcut icon from that image and the Start menu and desktop shortcuts,
// and ends with Play. setup.txt in the install folder marks it done; later starts go straight into the
// game. The window comes back only to redo a step: a port update with other shaders to prepare (the
// recipe marker), or a new graphics card or driver (gpu.txt): then a small "Updating shaders" window with
// one bar, then the game.
//
// Switches: ts3_setup (false: never show it), ts3_setup_force (tests: show it even with a game),
// ts3_gpu_check, the SDK's setup_* test
// switches (setup_test_choices, setup_shortcut_folder, setup_test_snap_dir).

#include "topspin3_install.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/platform.h>
#include <rex/ui/native_setup.h>

#include "topspin3_icon.h"
#include "topspin3_launcher.h"
#include "topspin3_shader_prep.h"

#if REX_PLATFORM_WIN32
#include <windows.h>
#endif

REXCVAR_DEFINE_BOOL(ts3_setup, true, "Top Spin 3",
                    "Show the setup window (disc image, install location, shortcuts) when no playable game "
                    "is found, and redo a step after a port update or a new graphics driver");
REXCVAR_DEFINE_BOOL(ts3_setup_force, false, "Top Spin 3/Debug",
                    "Tests: show the setup window even when a playable game is found");
REXCVAR_DEFINE_BOOL(ts3_gpu_check, true, "Top Spin 3",
                    "Installed copies: when the graphics card or driver changed since the shaders were "
                    "compiled (gpu.txt), compile them again in a small window before the game starts");

namespace ts3 {

namespace fs = std::filesystem;
namespace setup = rex::ui::setup;

#if !REX_PLATFORM_WIN32

bool RunSetup(const fs::path&, const fs::path&, bool, fs::path*) {
  return true;
}

#else

namespace {

constexpr const char* kGameName = "Top Spin 3";
constexpr const char* kExe = "topspin3.exe";
constexpr const char* kIcon = "topspin3.ico";
// Raised when a port update needs more than the shaders redone (setup.txt holds the last one done).
constexpr int kSetupVersion = 1;
constexpr const char* kMarker = "setup.txt";
constexpr const char* kGpuFile = "gpu.txt";

// config/supported-discs.json
constexpr const char* kDiscName = "Top Spin 3 (USA, Europe) (En,Fr,De,Es,It).iso";
constexpr uint64_t kDiscSize = 7835492352ull;
constexpr const char* kDiscSha1 = "2F095E3A6EE853BB6B5E49CB9A015E8A6ACBEE9F";

int ReadMarker(const fs::path& dir) {
  int version = 0;
  if (FILE* f = rex::filesystem::OpenFile(dir / kMarker, "rb")) {
    if (fscanf(f, "%d", &version) != 1) {
      version = 0;
    }
    fclose(f);
  }
  return version;
}

std::string WriteMarker(const fs::path& dir) {
  FILE* f = rex::filesystem::OpenFile(dir / kMarker, "wb");
  if (!f) {
    return "Couldn't write setup.txt in the install folder.";
  }
  fprintf(f, "%d\n", kSetupVersion);
  return fclose(f) == 0 ? std::string() : std::string("Couldn't write setup.txt in the install folder.");
}

// "<done> <total>" from a progress file (0 0 if none yet).
void ReadProgress(const fs::path& file, uint64_t* done, uint64_t* total) {
  *done = *total = 0;
  if (FILE* f = rex::filesystem::OpenFile(file, "rb")) {
    unsigned long long d = 0, t = 0;
    if (fscanf(f, "%llu %llu", &d, &t) == 2) {
      *done = d;
      *total = t;
    }
    fclose(f);
  }
}

std::string ReadGpuFile(const fs::path& dir) {
  std::string line;
  if (FILE* f = rex::filesystem::OpenFile(dir / kGpuFile, "rb")) {
    char buffer[512] = {};
    if (fgets(buffer, sizeof(buffer), f)) {
      line = buffer;
    }
    fclose(f);
  }
  while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) {
    line.pop_back();
  }
  return line;
}

// The disc check as the window shows it: refused (another game or version), ready (the tested dump), or
// ready with a "not tested" note (another dump or an extracted folder with the same game program).
setup::DiscCheck CheckForSetup(const fs::path& p) {
  const auto check = CheckGame(p);
  if (!check.ok) {
    return {false, check.message};
  }
  std::error_code ec;
  if (fs::is_directory(p, ec)) {
    return {true,
            "An extracted game folder. Its game program is Top Spin 3 version 0.0.0.1, the version this port was "
            "made from, so it should work; folders aren't tested.",
            true};
  }
  if (fs::file_size(p, ec) != kDiscSize) {
    return {true,
            "Not the recommended dump. Its game program is Top Spin 3 version 0.0.0.1, the version this port was "
            "made from, so it should work; this dump isn't tested.",
            true};
  }
  return {true, check.message};
}

// The game's title image from the picked disc's default.xex, as an .ico for the setup window.
fs::path DiscIcon(const fs::path& disc) {
  std::string error;
  const std::vector<uint8_t> png = TitleImageFromXex(ReadGameXex(disc, &error));
  std::error_code ec;
  const fs::path ico = fs::temp_directory_path(ec) / "topspin3_setup.ico";
  if (png.empty() || ec || !WriteIconFromPng(png, ico)) {
    REXLOG_WARN("Setup: no title image in the disc's default.xex");
    return {};
  }
  return ico;
}

// The internal resolution that matches the display: the exact multiple of 720 lines, else the next one
// above it (drawn larger and scaled down); a display up to ~10% taller than a step stays on it (Steam
// Deck 800 -> 1x, 1080 -> 2x, 1440 -> 2x, 1600 -> 3x, 2160 -> 3x, 2880 -> 4x).
int ScaleForDisplay(int height) {
  return std::clamp(int(std::ceil(double(height) / 720.0 - 0.15)), 1, 4);
}

// First install: the player's settings start with the internal resolution that matches their display
// (the console's 720p is the shipped default). Kept if they already set it.
void WriteDisplayDefaults(const fs::path& install) {
  const fs::path file = install / "topspin3.user.toml";
  std::string text;
  if (FILE* f = rex::filesystem::OpenFile(file, "rb")) {
    char buffer[4096];
    size_t n;
    while ((n = fread(buffer, 1, sizeof(buffer), f)) > 0) {
      text.append(buffer, n);
    }
    fclose(f);
  }
  if (text.find("draw_resolution_scale_x") != std::string::npos) {
    return;
  }
  DEVMODEW mode{};
  mode.dmSize = sizeof(mode);
  if (!EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode) || !mode.dmPelsHeight) {
    return;
  }
  const int scale = ScaleForDisplay(int(mode.dmPelsHeight));
  if (FILE* f = rex::filesystem::OpenFile(file, "ab")) {
    fprintf(f, "%sdraw_resolution_scale_x = %d\ndraw_resolution_scale_y = %d\n",
            text.empty() || text.back() == '\n' ? "" : "\n", scale, scale);
    fclose(f);
  }
  REXLOG_INFO("Setup: display {}x{} at {} Hz -> internal resolution {}x ({}x{})", mode.dmPelsWidth,
              mode.dmPelsHeight, mode.dmDisplayFrequency, scale, 1280 * scale, 720 * scale);
}

fs::path InstalledCache(const fs::path& install) {
  // RecompLauncher: its data folder's (the installed exe's own start, below, gets the same variables).
  const fs::path data = RecompLauncherData();
  return data.empty() ? install / "userdata" / "cache" : data / "cache";
}

// The driver-side step: the installed exe prepares and builds every shader and pipeline (headless, the
// SDK's progress file), then the graphics card and driver they were built for go to gpu.txt. The same run
// saves the game's title image from its default.xex (topspin3_icon), used for the shortcuts.
setup::Step ShaderStep(const fs::path& install) {
  return {"Compiling shaders", 2.0, [=](setup::StepContext& ctx) {
            const fs::path progress = install / "setup_progress.txt";
            std::error_code ec;
            fs::remove(progress, ec);
            ctx.Detail("Reading the game's shaders");
            std::string error = setup::RunProgram(
                install / kExe,
                {"--build_shaders=true", "--shader_build_progress_file=" + rex::path_to_utf8(progress)}, install,
                ctx, [&]() {
                  uint64_t done, total;
                  ReadProgress(progress, &done, &total);
                  if (total) {
                    ctx.Progress(double(done) / double(total));
                    ctx.Detail(fmt::format("{} of {} compiled", done, total));
                  }
                });
            fs::remove(progress, ec);
            if (!error.empty()) {
              return error;
            }
            MarkShadersPrepared(InstalledCache(install));
            const std::string gpu = setup::GpuFingerprint();
            if (FILE* f = rex::filesystem::OpenFile(install / kGpuFile, "wb")) {
              fprintf(f, "%s\n", gpu.c_str());
              fclose(f);
            }
            REXLOG_INFO("Setup: shaders compiled for {}", gpu);
            return std::string();
          }};
}

std::vector<setup::Step> MakeSteps(const setup::Choices& c, const fs::path& exe_dir) {
  // RecompLauncher's folder is the install: the program stays where the launcher put it.
  const bool launcher = UnderRecompLauncher();
  const fs::path install = launcher ? exe_dir : c.install_dir;
  const fs::path exe = install / kExe;
  std::vector<setup::Step> steps;
  // Again just before copying: the disc may have changed since it was picked.
  const fs::path disc = c.discs[0];
  steps.push_back({"Checking the disc", 0.05, [=](setup::StepContext& ctx) {
                     ctx.Detail(rex::path_to_utf8(disc.filename()));
                     const auto check = CheckForSetup(disc);
                     ctx.Progress(1.0);
                     return check.ok ? std::string() : check.message;
                   }});
  steps.push_back({"Installing the game", 0.3, [=](setup::StepContext& ctx) {
                     std::error_code ec;
                     if (!fs::equivalent(exe_dir, install, ec)) {
                       std::string error = setup::CopyFolder(
                           exe_dir, install, {"licenses"},
                           {"topspin3.user.toml", kIcon, kMarker, kGpuFile, "portable.txt", "setup_progress.txt",
                            "*.iso", "*.pdb", "*.ilk", "*.exp", "*.lib", "*.bin", "*.part", "*.ninja",
                            ".ninja_deps", ".ninja_log", "*.cmake", "*.rc", "*.in", "*.pc", "*.log",
                            "CMakeCache.txt", "compile_commands.json"},
                           ctx);
                       if (!error.empty()) {
                         return error;
                       }
                     }
                     if (!fs::exists(exe, ec)) {
                       return std::string("The program (topspin3.exe) isn't in the install folder.");
                     }
                     WriteDisplayDefaults(install);
                     // Saves, settings, shaders and logs stay in the install folder (one folder to keep or
                     // delete). RecompLauncher: the saves go to its data folder instead.
                     if (!launcher && !fs::exists(install / "portable.txt", ec)) {
                       if (FILE* f = rex::filesystem::OpenFile(install / "portable.txt", "wb")) {
                         fclose(f);
                       }
                     }
                     return std::string();
                   }});
  steps.push_back({"Installing the game", 6.0, [=](setup::StepContext& ctx) {
                     return setup::ExtractDiscImage(disc, install / "game", ctx);
                   }});
  steps.push_back(ShaderStep(install));
  if (launcher) {  // no shortcuts: the game is started from RecompLauncher
    steps.push_back({"Finishing", 0.01, [=](setup::StepContext& ctx) {
                       ctx.Progress(1.0);
                       return WriteMarker(install);
                     }});
    return steps;
  }
  const bool desktop = c.desktop_shortcut, start_menu = c.start_menu_shortcut;
  steps.push_back({"Creating shortcuts", 0.2, [=](setup::StepContext& ctx) {
                     ctx.Detail("Icon");
                     const fs::path icon = install / kIcon;
                     if (!WriteShortcutIcon(IconPath(install / "userdata", ".png"), icon)) {
                       return std::string("Couldn't make the icon from the game's title image.");
                     }
                     const std::string lnk = std::string(kGameName) + ".lnk";
                     if (start_menu) {
                       ctx.Detail("Start menu");
                       std::string error =
                           setup::MakeShortcut(setup::StartMenuFolder() / fs::u8path(lnk), exe, icon, kGameName);
                       if (!error.empty()) {
                         return error;
                       }
                     }
                     if (desktop) {
                       ctx.Detail("Desktop");
                       std::string error =
                           setup::MakeShortcut(setup::DesktopFolder() / fs::u8path(lnk), exe, icon, kGameName);
                       if (!error.empty()) {
                         return error;
                       }
                     }
                     ctx.Progress(1.0);
                     return WriteMarker(install);
                   }});
  return steps;
}

bool StartInstalled(const fs::path& install) {
  const fs::path exe = install / kExe;
  std::wstring cmd = L"\"" + exe.wstring() + L"\"";
  STARTUPINFOW si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, install.c_str(), &si, &pi)) {
    REXLOG_ERROR("Setup: couldn't start {} ({})", rex::path_to_utf8(exe), GetLastError());
    return false;
  }
  REXLOG_INFO("Setup: started the installed game (pid {})", pi.dwProcessId);
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return true;
}

// The small window with one bar that only compiles the shaders again, then plays.
bool RunShaderUpdate(const fs::path& exe_dir, const char* intro) {
  setup::Options update;
  update.game_name = kGameName;
  update.window_title = kGameName;
  update.intro = intro;
  update.run_at_once = true;
  update.play_when_done = true;
  update.preset.install_dir = exe_dir;
  update.icon = exe_dir / kIcon;
  update.make_steps = [exe_dir](const setup::Choices&) { return std::vector<setup::Step>{ShaderStep(exe_dir)}; };
  const setup::Outcome outcome = setup::Run(update, nullptr);
  return outcome != setup::Outcome::kClosed;
}

}  // namespace

bool RunSetup(const fs::path& exe_dir, const fs::path& cache_root, bool scripted, fs::path* game_path) {
  const bool test = !rex::cvar::GetFlagByName("setup_test_choices").empty();
  if (!REXCVAR_GET(ts3_setup) || rex::cvar::GetFlagByName("build_shaders") == "true") {
    return true;
  }
  const bool playable = CheckGame(*game_path).ok;
  const int marker = ReadMarker(exe_dir);
  // RecompLauncher placed the disc (or the player did): Play starts the game, no window first. The
  // shaders the game lacks are built as it starts (ts3::PrepareShaders).
  const bool launcher = UnderRecompLauncher();
  if (launcher && playable && !test && !REXCVAR_GET(ts3_setup_force)) {
    return true;
  }
  // An installed copy (scripted runs too): shaders redone before play, never during it.
  if (playable && marker >= kSetupVersion && !test && !REXCVAR_GET(ts3_setup_force)) {
    if (!ShadersPrepared(cache_root)) {
      REXLOG_INFO("Setup: this version of the port has other shaders: preparing them");
      return RunShaderUpdate(exe_dir, "Preparing the shaders for this version.");
    }
    if (!REXCVAR_GET(ts3_gpu_check)) {
      return true;
    }
    const std::string gpu = setup::GpuFingerprint();
    const std::string saved = ReadGpuFile(exe_dir);
    if (gpu.empty() || gpu == saved) {
      return true;
    }
    REXLOG_INFO("Setup: graphics card or driver changed ({} -> {}): updating the shaders",
                saved.empty() ? std::string("none saved") : saved, gpu);
    return RunShaderUpdate(exe_dir, "Updating shaders for your new graphics driver.");
  }
  if (scripted && !test) {
    return true;
  }
  if (playable && !REXCVAR_GET(ts3_setup_force) && !test) {
    return true;
  }

  setup::Options options;
  options.game_name = kGameName;
  options.intro = "Installs the game from your own disc image or game folder. It is only read.";
  options.discs.push_back({"Disc image or game folder", kDiscName, kDiscSize, kDiscSha1, false, ""});
  options.check_disc = [](size_t, const fs::path& p) { return CheckForSetup(p); };
  options.disc_icon = [](size_t, const fs::path& p) { return DiscIcon(p); };
  if (marker > 0) {
    options.icon = exe_dir / kIcon;
  }
  options.space_needed = [](const setup::Choices& c) {
    uint64_t bytes = uint64_t(1024) << 20;  // shaders, saves, logs
    if (!c.discs.empty() && !c.discs[0].empty()) {
      bytes += setup::DiscImageBytes(c.discs[0]);
    }
    return bytes;
  };
  options.make_steps = [exe_dir](const setup::Choices& c) { return MakeSteps(c, exe_dir); };
  options.done_text =
      "Start it from the Start menu or the desktop. The disc image isn't needed any more. The options are in "
      "PC SETTINGS in the game's main menu.";
  options.preset.discs.resize(1);
  if (marker > 0) {
    options.preset.install_dir = exe_dir;  // run again where it is installed (repair)
  }
  if (launcher) {  // Easy Setup skipped: installs into RecompLauncher's folder, no shortcuts
    options.intro = "Installs the game into RecompLauncher's folder for it, from your own disc image or game "
                    "folder. It is only read.";
    options.default_install_dir = exe_dir;
    options.preset.install_dir = exe_dir;
    options.preset.desktop_shortcut = false;
    options.preset.start_menu_shortcut = false;
    options.done_text = "Start it from RecompLauncher. The disc image isn't needed any more. The options are in "
                        "PC SETTINGS in the game's main menu.";
  }
  // A disc image next to the program is filled in.
  if (!playable && !game_path->empty() && !fs::is_directory(*game_path)) {
    options.preset.discs[0] = *game_path;
  }

  setup::Choices chosen;
  const setup::Outcome outcome = setup::Run(options, &chosen);
  switch (outcome) {
    case setup::Outcome::kUnavailable:
      return playable;
    case setup::Outcome::kClosed:
      return false;
    case setup::Outcome::kPlay:
      break;
  }
  std::error_code ec;
  if (launcher || fs::equivalent(chosen.install_dir, exe_dir, ec)) {
    *game_path = exe_dir / "game";
    return true;
  }
  StartInstalled(chosen.install_dir);
  return false;
}

#endif

}  // namespace ts3
