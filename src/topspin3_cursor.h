// Top Spin 3's menu cursor: the menus' white bar with its red rim and glow. Drawn from code, no game art.
#pragma once
#include <rex/ui/menu_cursor.h>

namespace ts3 {

inline rex::ui::MenuCursorStyle MakeMenuCursor() {
  using Layer = rex::ui::MenuCursorLayer;
  const std::vector<std::array<float, 2>> arrow = {
      {0.03f, 0.04f}, {0.03f, 0.80f}, {0.215f, 0.625f}, {0.345f, 0.925f}, {0.475f, 0.868f}, {0.348f, 0.575f}, {0.60f, 0.565f}};
  rex::ui::MenuCursorStyle style;
  style.normal = {
      Layer{arrow, 0.03f, 0.15f, 0, 0, {255, 30, 34, 150}, {255, 30, 34, 150}},
      Layer{arrow, 0.062f, 0, 0, 0, {232, 26, 36, 255}, {150, 10, 18, 255}},
      Layer{arrow, 0.012f, 0, 0, 0, {255, 255, 255, 255}, {222, 222, 226, 255}},
  };
  style.pressed = {
      Layer{arrow, 0.03f, 0.21f, 0, 0, {255, 40, 40, 210}, {255, 40, 40, 210}},
      Layer{arrow, 0.062f, 0, 0, 0, {255, 255, 255, 255}, {240, 240, 240, 255}},
      Layer{arrow, 0.012f, 0, 0, 0, {240, 34, 42, 255}, {168, 12, 22, 255}},
  };
  return style;
}

}  // namespace ts3
