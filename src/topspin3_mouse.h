// topspin3 - the mouse in the game's own menus (topspin3_mouse.cpp).
#pragma once

#include <cstdint>
#include <functional>
#include <vector>

namespace ts3 {

// One text the game drew, in its 2D frame: 480 units tall, origin at the screen centre, y up.
struct DrawnText {
  uint32_t node = 0;
  float x0 = 0, x1 = 0, y0 = 0, y1 = 0;  // its text box
  bool glyph = false;                    // a single button glyph (the A icon by a focused row)
  bool a_button = false;                 // that glyph marks the focus: A (U+2123) or left/right (U+214D)
  uint16_t first_char = 0;
  bool start_prompt = false;             // a prompt with the START glyph (U+212B), e.g. the pause menu's RESUME
  bool back_prompt = false;              // a prompt with the B glyph (U+2124), e.g. a box's CANCEL
  bool x_prompt = false;                 // a prompt with the X glyph (U+2125), e.g. the player picker's INFO
  bool y_prompt = false;                 // a prompt with the Y glyph (U+2126), e.g. the pickers' RANDOM
  std::vector<uint32_t> ancestors;       // parent node, its parent, ...
};

bool MenuMouseEnabled();
// A menu list with the game's focus is on screen (as the menu mouse sees it; false with it off).
bool MenuShown();
// The mouse cursor: `show` is called (from the menu mouse's thread) with true when one of the game's menus is up
// and the mouse was used last, false in play and while a pad or the keyboard is used.
void SetMenuCursorSwitch(std::function<void(bool)> show);
// From the text-draw hook (guest draw thread), once per text.
void OnTextDrawn(DrawnText text);

}  // namespace ts3
