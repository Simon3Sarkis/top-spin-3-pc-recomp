// topspin3 - wide screens (21:9, 32:9 and other shapes wider than 16:9), NOTES 31. The method is Forza 3's
// (its forza3_widescreen.cpp, SDK commits a0ec58c8 / 7f4a3c28 / 646d939c on topspin3):
// - the game keeps drawing its 1280 x 720 frame (buffers, EDRAM tiles and passes unchanged);
// - the 3D cameras get the wide aspect: the game's only 16:9 float (0x820DF8AC, the aspect its cameras
//   use when given none: sub_82225240, sub_821EAAE0) is set to the wide one, the field of view being
//   vertical, so this is Hor+ (the same height, more to the sides);
// - the 2D layer (menus, HUD, text) is drawn narrower by the GPU emulation, picked by its vertex
//   shaders (SDK ui_squeeze_vs / ui_squeeze_x), so it keeps the 16:9 shape; full-width pieces fill the
//   wide picture (ui_wide_fill), the HUD's corner pieces go to its sides (ui_wide_hud);
// - the frame is shown at the wide shape (present_display_aspect), drawn with more pixels across than
//   down (draw_resolution_scale_x_factor), so it stays sharp.
// 16:9 (the default) changes nothing. Shapes narrower than 16:9 (16:10) keep the console's picture with
// bars above and below, as the console shows it on such a screen.

#include "topspin3_widescreen.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <string>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ui/window.h>

REXCVAR_DEFINE_STRING(aspect_ratio, "16:9", "Top Spin 3",
                      "Picture shape: 16:9 (original), auto (the display's), 21:9, 32:9, or any W:H wider "
                      "than 16:9: more of the court and crowd at the sides; menus keep 16:9, the HUD goes "
                      "to the sides. Narrower shapes (16:10) show the console's picture with bars")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);
REXCVAR_DEFINE_BOOL(ts3_wide_hud, true, "Top Spin 3",
                    "Wide pictures: the match HUD's side pieces (scoreboard, replay prompt) at the screen's "
                    "sides (true) or in the 16:9 middle (false)")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);
REXCVAR_DEFINE_BOOL(ts3_wide_log_scenes, false, "Top Spin 3/Debug",
                    "Wide pictures: log the UI scenes shown at each change (which decide the HUD's placement)");
// The game's 2D vertex shaders (ucode hashes) and where their positions are (SDK ui_squeeze_vs: :e an
// element matrix in c12-c15, :t row vectors in c0-c3, :s screen rows in c0, :p clip space, :f pictures).
REXCVAR_DEFINE_STRING(ts3_wide_ui_vs, "", "Top Spin 3/Debug",
                      "Wide pictures: the game's 2D vertex shaders for ui_squeeze_vs (empty = the built-in "
                      "list)");

REXCVAR_DEFINE_BOOL(ts3_video_mode_from_window, false, "Top Spin 3",
                    "The game's video mode takes the window's size when one is set (the SDK's way; a 16:10 "
                    "window then stretches the 16:9 picture). Off: the mode follows the resolution "
                    "setting (720p / 1080p, both 16:9, as on the console) and the window shows it with bars");

namespace {
constexpr double kGameAspect = 16.0 / 9.0;
constexpr uint32_t kCameraAspect = 0x820DF8AC;  // float 16/9, the cameras' default aspect
// From draw logs (wide1, main menu frame 1088; NOTES 31): the 2D layer is a flat 3D scene seen by its own
// 16:9 camera (c177-c180 world, c181-c184 view-projection: mode w). 5A509789 panels and pictures, 294295
// text (its pairs with other pixel shaders draw 3D markers in the match, with a depth test), 4D290DBF and
// B82C2899 backgrounds. Only draws without a depth test are squeezed (ui_squeeze_depth_off_only).
constexpr const char* kUiVertexShaders =
    "5A509789FA15F438:w,294295498C783523:w,4D290DBF98B2AD38:w,B82C2899A472BF56:w";

uint8_t* g_base = nullptr;
bool g_wide = false;
bool g_hud_only = false;

// The match's own scenes: the HUD, the player tags, replays and the court's scoreboards / speed screens.
bool IsMatchHudScene(const std::string& name) {
  return name == "SIGMatch" || name == "SIGPlayerID" || name == "SInGameReplay" || name.rfind("SField", 0) == 0;
}

void ApplyHudPlacement() {
  rex::cvar::SetFlagByName("ui_wide_hud", g_wide && g_hud_only && REXCVAR_GET(ts3_wide_hud) ? "true" : "false");
}

void SetCameraAspect(double aspect) {
  if (!g_base) {
    return;
  }
  const float value = float(aspect > 0.0 ? aspect : kGameAspect);
  uint32_t bits;
  std::memcpy(&bits, &value, 4);
  rex::memory::store_and_swap<uint32_t>(g_base + kCameraAspect, bits);
}

double ParseAspect(std::string text) {
  for (auto& c : text) {
    c = char(std::tolower(static_cast<unsigned char>(c)));
  }
  if (text.empty() || text == "16:9" || text == "original") {
    return 0.0;
  }
  if (text == "auto") {
    const auto displays = rex::ui::EnumerateDisplays();
    if (displays.empty()) {
      return 0.0;
    }
    int index = rex::cvar::Query<int32_t>("monitor") - 1;
    if (index < 0 || index >= int(displays.size())) {
      index = 0;
    }
    const auto& d = displays[size_t(index)];
    return d.width > 0 && d.height > 0 ? double(d.width) / double(d.height) : 0.0;
  }
  if (text == "21:9") {
    return 64.0 / 27.0;  // the marketing name of 2560 x 1080 displays
  }
  const size_t colon = text.find(':');
  if (colon == std::string::npos) {
    return 0.0;
  }
  try {
    const double w = std::stod(text.substr(0, colon));
    const double h = std::stod(text.substr(colon + 1));
    return w > 0.0 && h > 0.0 ? w / h : 0.0;
  } catch (...) {
    return 0.0;
  }
}
}  // namespace

namespace ts3 {

double WideAspect() {
  const double a = ParseAspect(REXCVAR_GET(aspect_ratio));
  return a > kGameAspect + 0.01 ? std::min(a, 32.0 / 9.0) : 0.0;
}

void SetWideScreenBase(uint8_t* base) { g_base = base; }

void PinVideoMode() {
  if (REXCVAR_GET(ts3_video_mode_from_window) || rex::cvar::HasNonDefaultValue("video_mode_width") ||
      rex::cvar::HasNonDefaultValue("video_mode_height")) {
    return;
  }
  // The SDK then takes the resolution preset (720p / 1080p) instead of the window's size.
  rex::cvar::SetFlagByName("video_mode_follows_window", "false");
}

bool ApplyWideScreenSettings() {
  const double a = WideAspect();
  SetCameraAspect(a);
  g_wide = a > 0.0;
  ApplyHudPlacement();
  if (a <= 0.0) {
    rex::cvar::SetFlagByName("ui_squeeze_vs", "");
    rex::cvar::SetFlagByName("ui_squeeze_depth_off_only", "false");
    rex::cvar::SetFlagByName("ui_wide_fill", "false");
    rex::cvar::SetFlagByName("ui_wide_hud", "false");
    rex::cvar::SetFlagByName("ui_squeeze_x", "1");
    rex::cvar::SetFlagByName("present_display_aspect", "0");
    rex::cvar::SetFlagByName("draw_resolution_scale_x_factor", "1");
    return false;
  }
  const std::string vs = REXCVAR_GET(ts3_wide_ui_vs).empty() ? kUiVertexShaders : REXCVAR_GET(ts3_wide_ui_vs);
  rex::cvar::SetFlagByName("draw_resolution_scale_x_factor", std::to_string(a / kGameAspect));
  const bool ok = rex::cvar::SetFlagByName("ui_squeeze_vs", vs) &&
                  rex::cvar::SetFlagByName("ui_squeeze_x", std::to_string(kGameAspect / a)) &&
                  rex::cvar::SetFlagByName("ui_wide_fill", "true") &&
                  rex::cvar::SetFlagByName("ui_squeeze_depth_off_only", "true") &&

                  rex::cvar::SetFlagByName("ui_wide_hud_zone", "0.25") &&
                  rex::cvar::SetFlagByName("present_display_aspect", std::to_string(a));
  REXLOG_INFO("ts3: wide picture {:.3f}:1 (cameras Hor+, menus 16:9, {} 2D shaders){}", a,
              std::count(vs.begin(), vs.end(), ',') + (vs.empty() ? 0 : 1),
              ok ? "" : " - the GPU settings for it are missing");
  return ok;
}

void SetUiScenes(const std::set<std::string>& shown) {
  bool match = false, other = false;
  std::string list;
  for (const std::string& name : shown) {
    (IsMatchHudScene(name) ? match : other) = true;
    list += (list.empty() ? "" : " ") + name;
  }
  const bool hud_only = match && !other;
  if (REXCVAR_GET(ts3_wide_log_scenes)) {
    REXLOG_INFO("ts3 wide: scenes shown [{}] -> HUD to the sides {}", list, hud_only);
  }
  if (hud_only != g_hud_only) {
    g_hud_only = hud_only;
    ApplyHudPlacement();
  }
}

}  // namespace ts3
