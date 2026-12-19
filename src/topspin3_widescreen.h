// topspin3 - wide screens: see topspin3_widescreen.cpp.

#pragma once

#include <cstdint>
#include <set>
#include <string>

namespace ts3 {

// The wide aspect asked for (aspect_ratio), or 0 for the original picture.
double WideAspect();
// The guest memory, for the cameras' aspect constant. Before ApplyWideScreenSettings.
void SetWideScreenBase(uint8_t* base);
// Before the game starts: its video mode from the resolution setting, not the window (ts3_video_mode_from_window).
void PinVideoMode();
// Once the GPU is set up, and when aspect_ratio changes: the cameras' aspect, the 2D squeeze, display
// shape and render scale. True when the picture is wide.
bool ApplyWideScreenSettings();

// The game's UI scenes now shown (topspin3_menu.cpp): the match HUD goes to the wide picture's sides only
// while nothing but the match's own scenes are shown (menus, the pause menu and boxes stay in the middle).
void SetUiScenes(const std::set<std::string>& shown);

inline constexpr const char* kPictureShapeHelp =
    "Wider shapes show more of the court and crowd at the sides; the menus stay 16:9 in the middle, the "
    "match HUD goes to the sides. Auto: your display's shape (16:9 pictures with bars on narrower ones).";

}  // namespace ts3
