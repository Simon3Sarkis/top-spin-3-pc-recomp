// Top Spin 3's pause menu style: rounded glass rows, the focused one white between red corner
// brackets with a red light round it, a red band along the bottom, everything in capitals.
// Copy it into the game's src and give MakePauseMenuStyle's result to rex::ui::PauseMenuConfig.
#pragma once

#include <rex/ui/overlay/pause_menu_style.h>

namespace pause_styles::top_spin_3 {

inline rex::ui::PauseMenuStyle MakePauseMenuStyle() {
  using namespace rex::ui::pause_menu;
  constexpr Color kRed = 0xE81A24FF, kInk = 0x121316FF;
  PauseMenuStyle s;
  s.uppercase = true;

  auto& l = s.layout;
  l.row_height = 60;
  l.row_gap = 12;
  l.row_padding = 28;
  l.title_top = 92;
  l.title_height = 76;
  l.rows_top = 212;
  l.panel_top = 212;
  l.panel_gap = 60;
  l.footer_height = 60;
  l.footer_bottom = 44;

  s.title = {46, 0xFFFFFFFF, 0x00000090, 2, 3};
  s.row = {23, 0x1B1D21FF, 0xFFFFFF70, 0, 1};
  s.row_focused = {24, 0x000000FF};
  s.row_open = {23, 0x000000FF};
  s.panel_title = {27, 0xFFFFFFFF, 0x00000080, 1, 2};
  s.help = {20, 0xF0F1F3FF};
  s.tab = {17, 0xD8DADEFF};
  s.tab_open = {17, 0x000000FF};
  s.setting = {19, 0xFFFFFFFF, 0x00000060, 1, 1};
  s.setting_focused = {19, 0x000000FF};
  s.value = {18, 0xFFFFFFFF, 0x00000060, 1, 1};
  s.value_focused = {18, 0x000000FF};
  s.restart = {12, 0xFF8A8AFF};
  s.restart_focused = {12, 0xB40010FF};
  s.box_title = {29, 0xFFFFFFFF};
  s.box_text = {20, 0xF0F1F3FF};
  s.button = {21, 0x1B1D21FF, 0xFFFFFF70, 0, 1};
  s.button_focused = {21, 0x000000FF};
  s.footer = {18, 0xFFFFFFFF, 0x00000060, 1, 1};

  s.scrim = {
      Fill({}, Flat(0x05060890)),
      Fill({WindowNear(), WindowNear(), {0.62f, 0, true}, WindowFar()},
           Across(0x05060890, 0x05060800)),
  };
  s.title_part = {
      Fill({Near(0), Far(-4), Near(92), Far(0)}, Across(0xFF2A34FF, 0xB00008FF)),
      Fill({Near(92), Far(-3), Near(540), Far(-1)}, Across(0xFFFFFF90, 0xFFFFFF00)),
  };

  // Glass: a body, a brighter upper half, a light rim.
  const auto glass = [](float radius) {
    return Shapes{
        Glow(Inset(0), Flat(0x00000060), 10, radius),
        Fill({}, Down(0xDCDEE2E0, 0x9DA1A8E0), radius),
        Fill({Near(2), Near(2), Far(-2), At(0.5f)}, Down(0xFFFFFFB0, 0xFFFFFF38), radius - 2,
             kTopCorners),
        Outline({}, Down(0xFFFFFFD0, 0xFFFFFF50), 1.5f, radius),
    };
  };
  const auto lit = [=](float radius, float out, float corner) {
    return Shapes{
        Glow(Inset(0), Flat(0xFF1420D0), 22, radius),
        Fill({}, Down(0xFFFFFFFF, 0xE9EAECFF), radius),
        Brackets(Inset(-out), Flat(kRed), 4, corner),
    };
  };
  s.row_part = glass(14);
  s.row_focused_part = lit(14, 6, 24);
  s.row_open_part = {
      Fill({}, Down(0xFFFFFFFF, 0xE9EAECFF), 14),
      Outline(Inset(-2), Flat(kRed), 3, 16),
  };

  const Shapes panel = {
      Glow(Inset(0), Flat(0x00000080), 24, 20),
      Fill({}, Down(0x24272DE8, 0x121418E8), 20),
      Fill({Near(2), Near(2), Far(-2), Near(72)}, Down(0xFFFFFF22, 0xFFFFFF06), 18, kTopCorners),
      Outline({}, Down(0xFFFFFF80, 0xFFFFFF28), 1.5f, 20),
  };
  s.help_panel = panel;
  s.settings_panel = panel;
  s.box = panel;
  s.box.insert(s.box.begin(), Fill({}, Flat(0x1A1C21FF), 20));  // nothing shines through a question
  s.box_scrim = {Fill({}, Flat(0x000000A0))};

  s.tab_part = {Fill({}, Flat(0xFFFFFF1C), 10), Outline({}, Flat(0xFFFFFF30), 1, 10)};
  s.tab_open_part = {
      Fill({}, Down(0xFFFFFFFF, 0xE2E4E7FF), 10),
      Fill({Near(14), Far(-4), Far(-14), Far(0)}, Flat(kRed)),
  };
  s.setting_part = {Fill({}, Flat(0xFFFFFF16), 10)};
  s.setting_focused_part = lit(10, 4, 16);
  s.settings_help = {Fill({}, Flat(0x00000070), 10)};
  s.button_part = glass(12);
  s.button_focused_part = lit(12, 6, 20);

  s.footer_part = {
      Fill({WindowNear(), Near(0), WindowFar(), Far(0)}, Down(0xB00008F0, 0x7C0000F0)),
      Fill({WindowNear(), Near(0), WindowFar(), Near(2)}, Flat(0xFF6A70B0)),
      Fill({WindowNear(), Far(-2), WindowFar(), Far(0)}, Flat(0x3C0000FF)),
  };

  s.arrow = 0xFFFFFFB0;
  s.arrow_focused = kRed;
  s.track = 0xFFFFFF38;
  s.track_focused = 0x00000030;
  s.mark = 0xFFFFFFC0;
  s.mark_focused = kRed;
  s.scroll_track = 0xFFFFFF28;
  s.scroll_thumb = 0xFFFFFFC0;
  s.key_fill = 0xF4F4F5FF;
  s.key_edge = 0x4A0004FF;
  s.key_text = kInk;
  s.pad_fill = 0x1A1B1EFF;
  s.pad_edge = 0xFFFFFF70;
  return s;
}

}  // namespace pause_styles::top_spin_3
