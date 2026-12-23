// topspin3 - the mouse in the game's own menus (switch ts3_menu_mouse).
//
// The game has no pointer; its menus move a focus with the d-pad and act on A / B. This works from what
// the game draws: every text goes through the text-draw hook (sub_822F6D60, topspin3_menu.cpp) with its
// box in the game's 2D frame (480 units tall, centre origin, y up; NOTES 26). The focused row is the one
// the game puts its A-button glyph beside; the rows of that list are the texts that share the nearest
// common node ancestor with it (a popup's rows, not the dimmed menu behind it). Then:
//   - pointer moved onto another row of the list -> d-pad presses, one at a time, until the game's focus
//     is there (the game moves, animates and sounds as with a pad);
//   - left click on a row -> the same, then A; right click -> B (a binding in the config);
//   - Escape -> B while a list is shown (back), START otherwise (pause in a match) and on screens that
//     prompt START (the pause menu's RESUME: Escape closes it again); also B wherever a text prompts B
//     and not START (a message box's CANCEL, also over the pause menu);
//   - wheel -> d-pad up / down (bindings in the config);
//   - the player and venue pickers (carousels, no focus mark; told apart by their footers: RANDOM (Y),
//     and INFO (X) on the player picker): a click on a player k places from the centre steps the
//     carousel k times, on the centre player A; on the venue strip's arrows left / right, on the
//     venue picture A.
// Needs the SDK keyboard driver (mnk_mode); nothing changes when the switch is off.

#include "topspin3_mouse.h"
#include "topspin3_pause.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <mutex>
#include <thread>
#include <unordered_map>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/input/active_device.h>
#include <rex/input/input.h>
#include <rex/input/mnk/mnk_input_driver.h>
#include <rex/logging.h>

REXCVAR_DEFINE_BOOL(ts3_menu_mouse, true, "Top Spin 3",
                    "Mouse in the game's menus: pointing at a row moves the game's focus there, left click "
                    "picks it, Escape goes back while a menu is shown. Off = the console's pad-only menus");
REXCVAR_DEFINE_BOOL(ts3_menu_mouse_log, false, "Top Spin 3/Debug",
                    "Log what the menu mouse sees and does (rows, focus, pointer, presses)");

namespace ts3 {
namespace {

using Clock = std::chrono::steady_clock;

struct Frame {
  std::vector<DrawnText> texts;
  Clock::time_point time;
};

std::mutex g_mutex;
std::vector<DrawnText> g_building;
Frame g_frame;              // the last whole frame of texts
uint64_t g_frame_count = 0;
std::once_flag g_thread_once;
std::atomic<bool> g_menu_shown{false};
std::function<void(bool)> g_show_cursor;  // set before the thread starts

// Whether the mouse was the last thing used: moved or clicked, no pad and no menu key since.
bool MouseUsedLast() {
  namespace mnk = rex::input::mnk;
  static bool mouse = false, seen = false;
  static float last_x = 0, last_y = 0;
  float x = 0, y = 0;
  if (mnk::PointerInWindow(&x, &y)) {
    mouse |= seen && (x != last_x || y != last_y);
    seen = true;
    last_x = x;
    last_y = y;
  }
  mouse |= mnk::KeyDown("LMB") || mnk::KeyDown("RMB");
  for (const char* key : {"Up", "Down", "Left", "Right", "Return", "Space", "Backspace", "Escape"}) {
    if (mnk::KeyDown(key)) {
      mouse = false;
    }
  }
  if (rex::input::IsController(rex::input::LastUsedInput())) {
    mouse = false;
  }
  return mouse;
}

void UpdateCursor(bool menu_up) {
  static int shown = -1;
  const bool show = MouseUsedLast() && menu_up;
  if (g_show_cursor && int(show) != shown) {
    shown = show;
    g_show_cursor(show);
  }
}

int64_t Ms(Clock::time_point t) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(t.time_since_epoch()).count();
}

struct Row {
  float x0, x1, cy;          // the row's texts' extent, centre height
  std::vector<int> texts;    // indices into the frame's texts
};

struct ListView {
  bool start_prompt = false; // the screen prompts START (Escape stays START)
  std::vector<Row> rows;     // top to bottom
  int focus = -1;            // index into rows
  bool value_row = false;    // the focused row changes a value with left / right (its glyph is U+214D)
  float x0 = 0, x1 = 0;      // hit span across the list
};

// Depth (steps up from `chain`'s first entry) of the first ancestor `chain` shares with `other`.
int CommonDepth(const std::vector<uint32_t>& chain, const std::vector<uint32_t>& other) {
  for (size_t i = 0; i < chain.size(); ++i) {
    if (std::find(other.begin(), other.end(), chain[i]) != other.end()) {
      return int(i);
    }
  }
  return 1000;
}

// When each focus glyph node was first seen (and last seen): the newest one is the live focus. A popup's
// glyph is newer than the dimmed menu's behind it, and draw order doesn't tell them apart.
struct GlyphSeen {
  int64_t first, last;
};
std::unordered_map<uint32_t, GlyphSeen> g_glyph_seen;  // loop thread only

// The list holding the game's focus in this frame, if any.
bool FindList(const std::vector<DrawnText>& texts, int64_t now, ListView* out) {
  int icon = -1;
  int64_t newest = -1;
  for (int i = 0; i < int(texts.size()); ++i) {
    if (!texts[i].glyph || !texts[i].a_button) {
      continue;
    }
    auto [it, added] = g_glyph_seen.try_emplace(texts[i].node, GlyphSeen{now, now});
    if (!added && now - it->second.last > 500) {
      it->second.first = now;  // gone a while: back now counts as new
    }
    it->second.last = now;
    if (it->second.first >= newest) {
      newest = it->second.first;
      icon = i;
    }
  }
  if (g_glyph_seen.size() > 256) {
    std::erase_if(g_glyph_seen, [&](const auto& e) { return now - e.second.last > 2000; });
  }
  if (icon < 0) {
    return false;
  }
  const DrawnText& a = texts[icon];
  const float icon_cy = (a.y0 + a.y1) * 0.5f;
  // The focused text: on the glyph's line, the nearest (the A sits left of the row's text, the
  // left / right arrows in the middle of a value row).
  int focus = -1;
  float best = 1e9f;
  for (int i = 0; i < int(texts.size()); ++i) {
    const DrawnText& t = texts[i];
    if (t.glyph) {
      continue;
    }
    const float cy = (t.y0 + t.y1) * 0.5f;
    const float gap = std::max({0.0f, t.x0 - a.x1, a.x0 - t.x1});
    if (std::fabs(cy - icon_cy) < 14.0f && gap < 200.0f && std::fabs(cy - icon_cy) + gap * 0.1f < best) {
      best = std::fabs(cy - icon_cy) + gap * 0.1f;
      focus = i;
    }
  }
  if (focus < 0) {
    return false;
  }
  const DrawnText& f = texts[focus];
  const float focus_cy = (f.y0 + f.y1) * 0.5f;
  // Texts on other lines, by how far up their common ancestor with the focused text is.
  int nearest = 1000;
  std::vector<int> depth(texts.size(), 1000);
  for (int i = 0; i < int(texts.size()); ++i) {
    const DrawnText& t = texts[i];
    if (t.glyph || i == focus || std::fabs((t.y0 + t.y1) * 0.5f - focus_cy) < 6.0f) {
      continue;
    }
    depth[i] = CommonDepth(f.ancestors, t.ancestors);
    nearest = std::min(nearest, depth[i]);
  }
  // Rows: the focused line plus the lines whose texts join it at that depth.
  std::vector<int> members = {focus};
  for (int i = 0; i < int(texts.size()); ++i) {
    if (depth[i] == nearest && nearest < 1000) {
      members.push_back(i);
    }
  }
  std::vector<Row> rows;
  for (int i : members) {
    const DrawnText& t = texts[i];
    const float cy = (t.y0 + t.y1) * 0.5f;
    auto it = std::find_if(rows.begin(), rows.end(), [&](const Row& r) { return std::fabs(r.cy - cy) < 6.0f; });
    if (it == rows.end()) {
      rows.push_back({t.x0, t.x1, cy, {i}});
    } else {
      it->x0 = std::min(it->x0, t.x0);
      it->x1 = std::max(it->x1, t.x1);
      it->texts.push_back(i);
    }
  }
  if (rows.size() < 2) {
    return false;
  }
  const auto by_height = [](const Row& l, const Row& r) { return l.cy > r.cy; };
  std::sort(rows.begin(), rows.end(), by_height);
  // The last rows of the main menu (OPTIONS and the port's own two) hang in a group of their own: from there the rest of
  // the list is one more step up the tree. Other lines belong to it if they go on with the same left edge and distance.
  // (The focused row's text is moved aside by the A button: compare with another row's.)
  const auto has_focus = [&](const Row& r) { return std::find(r.texts.begin(), r.texts.end(), focus) != r.texts.end(); };
  const float left = (has_focus(rows[0]) ? rows[1] : rows[0]).x0;
  // (And up by a unit: take the distance of two other rows if there are any.)
  size_t pair = 0;
  for (size_t r = 0; r + 1 < rows.size(); ++r) {
    if (!has_focus(rows[r]) && !has_focus(rows[r + 1])) {
      pair = r;
      break;
    }
  }
  const float step = rows[pair].cy - rows[pair + 1].cy;
  for (bool more = true; more;) {
    more = false;
    for (int i = 0; i < int(texts.size()); ++i) {
      const DrawnText& t = texts[i];
      const float cy = (t.y0 + t.y1) * 0.5f;
      const bool next = std::fabs(cy - rows.front().cy - step) < 2.5f || std::fabs(rows.back().cy - step - cy) < 2.5f;
      if (depth[i] < 1000 && depth[i] > nearest && next && std::fabs(t.x0 - left) < 2.0f) {
        rows.push_back({t.x0, t.x1, cy, {i}});
        std::sort(rows.begin(), rows.end(), by_height);
        more = true;
      }
    }
  }
  if (REXCVAR_GET(ts3_menu_mouse_log)) {
    static size_t logged = 0;
    if (rows.size() != logged) {
      logged = rows.size();
      std::string line;
      for (int i = 0; i < int(texts.size()); ++i) {
        const DrawnText& t = texts[i];
        line += fmt::format(" {}{}({:.1f},{:.1f} d{})", t.glyph ? "g" : "", i == focus ? "F" : "", t.x0, (t.y0 + t.y1) * 0.5f,
                            depth[i]);
      }
      REXLOG_INFO("ts3 mouse: {} rows, nearest depth {}, step {:.1f}, left {:.1f}:{}", rows.size(), nearest, step, left, line);
    }
  }
  out->rows = std::move(rows);
  out->start_prompt = std::any_of(texts.begin(), texts.end(), [](const DrawnText& t) { return t.start_prompt; });
  out->focus = -1;
  out->value_row = a.first_char == 0x214D;
  out->x0 = 1e9f;
  out->x1 = -1e9f;
  for (int r = 0; r < int(out->rows.size()); ++r) {
    const Row& row = out->rows[r];
    if (std::find(row.texts.begin(), row.texts.end(), focus) != row.texts.end()) {
      out->focus = r;
    }
    out->x0 = std::min(out->x0, row.x0);
    out->x1 = std::max(out->x1, row.x1);
  }
  // The game's bars reach a little past their texts.
  const float pad = (out->x1 - out->x0) * 0.1f + 10.0f;
  out->x0 -= pad;
  out->x1 += pad;
  return out->focus >= 0;
}

// The row under the pointer (frame units), or -1.
int RowAt(const ListView& list, float u, float v) {
  if (u < list.x0 || u > list.x1) {
    return -1;
  }
  const int n = int(list.rows.size());
  for (int r = 0; r < n; ++r) {
    const float up = r > 0 ? (list.rows[r - 1].cy + list.rows[r].cy) * 0.5f
                           : list.rows[r].cy + (n > 1 ? (list.rows[0].cy - list.rows[1].cy) * 0.5f : 12.0f);
    const float down = r + 1 < n ? (list.rows[r].cy + list.rows[r + 1].cy) * 0.5f
                                 : list.rows[r].cy - (n > 1 ? (list.rows[n - 2].cy - list.rows[n - 1].cy) * 0.5f : 12.0f);
    if (v <= up && v > down) {
      return r;
    }
  }
  return -1;
}

void Loop() {
  namespace mnk = rex::input::mnk;
  using rex::input::X_INPUT_GAMEPAD_A;
  using rex::input::X_INPUT_GAMEPAD_B;
  using rex::input::X_INPUT_GAMEPAD_DPAD_DOWN;
  using rex::input::X_INPUT_GAMEPAD_DPAD_UP;
  int64_t release_at = 0;       // a held press ends then
  int64_t quiet_until = 0;      // no new press before then (the game's focus animation)
  uint64_t frame_at_press = 0;
  int target = -1;              // row the focus is being moved to
  bool click_pending = false;
  int64_t target_since = 0;
  bool lmb_was = false, esc_was = false;
  float last_px = -1, last_py = -1;
  bool have_pointer = false;  // the first pointer position seen is not a move (the pointer may rest on a row)
  bool taken = false;
  bool escape_taken = false;
  int64_t back_prompt_seen = -100000;  // a B prompt and no START prompt drawn (a box's CANCEL)
  int64_t carousel_seen = -100000;     // a RANDOM (Y) prompt drawn
  bool carousel_players = false;       // and INFO (X): the player picker, else the venue picker
  int steps = 0;                       // carousel steps still to press (< 0 left)
  ListView list;                // the last list seen
  int64_t list_seen = -100000;
  uint64_t list_frame = 0, last_frame = 0;
  int stable_focus = -1, stable_frames = 0;
  size_t logged_rows = 0;
  int logged_focus = -2, logged_hover = -2;

  auto press = [&](uint16_t buttons, int64_t now) {
    mnk::HoldButtons(buttons);
    release_at = now + 70;
    quiet_until = now + 70 + 200;
    frame_at_press = last_frame;
    stable_frames = 0;
    if (REXCVAR_GET(ts3_menu_mouse_log)) {
      REXLOG_INFO("ts3 mouse: press {:04X} (focus {} target {})", buttons, list.focus, target);
    }
  };

  for (;;) {
    std::this_thread::sleep_for(std::chrono::milliseconds(8));
    const int64_t now = Ms(Clock::now());
    if (release_at && now >= release_at) {
      mnk::HoldButtons(0);
      release_at = 0;
    }
    if (PauseMenuOpen()) {
      // The port's pause menu takes the mouse and the keys itself (from the window): only the cursor is ours.
      if (taken || escape_taken) {
        mnk::TakeKey("LMB", false);
        mnk::TakeKey("Escape", false);
        taken = escape_taken = false;
      }
      g_menu_shown.store(true, std::memory_order_relaxed);
      list = {};
      list_seen = back_prompt_seen = carousel_seen = -100000;
      click_pending = false;
      target = -1;
      steps = 0;
      lmb_was = mnk::KeyDown("LMB");
      esc_was = mnk::KeyDown("Escape");
      UpdateCursor(true);
      continue;
    }
    if (!REXCVAR_GET(ts3_menu_mouse)) {
      g_menu_shown.store(false, std::memory_order_relaxed);
      if (taken) {
        mnk::TakeKey("LMB", false);
        mnk::TakeKey("Escape", false);
        taken = false;
      }
      escape_taken = false;
      UpdateCursor(false);
      continue;
    }

    std::vector<DrawnText> texts;
    uint64_t frame_count;
    int64_t frame_ms;
    {
      std::lock_guard lock(g_mutex);
      texts = g_frame.texts;
      frame_count = g_frame_count;
      frame_ms = Ms(g_frame.time);
    }
    const bool new_frame = frame_count != last_frame;
    last_frame = frame_count;
    if (new_frame && now - frame_ms < 150) {
      ListView found;
      if (FindList(texts, now, &found)) {
        if (found.focus == stable_focus && found.rows.size() == list.rows.size()) {
          ++stable_frames;
        } else {
          stable_focus = found.focus;
          stable_frames = 0;
        }
        list = std::move(found);
        list_seen = now;
        list_frame = frame_count;
      } else {
        stable_frames = 0;
      }
      // A box's footer: one text with a B prompt and no START prompt (the dimmed pause menu behind it
      // keeps its "START RESUME" footer, run plan6b).
      const bool back = std::any_of(texts.begin(), texts.end(),
                                    [](const DrawnText& t) { return t.back_prompt && !t.start_prompt; });
      const bool y = std::any_of(texts.begin(), texts.end(), [](const DrawnText& t) { return t.y_prompt; });
      if (y) {
        carousel_seen = now;
        carousel_players =
            std::any_of(texts.begin(), texts.end(), [](const DrawnText& t) { return t.x_prompt; });
      }
      if (back) {
        if (REXCVAR_GET(ts3_menu_mouse_log) && now - back_prompt_seen > 1000) {
          REXLOG_INFO("ts3 mouse: a B prompt without START on screen");
        }
        back_prompt_seen = now;
      }
      if (REXCVAR_GET(ts3_menu_mouse_log)) {
        std::string glyphs;
        for (size_t i = 0; i < texts.size(); ++i) {
          if (texts[i].glyph) {
            glyphs += fmt::format(" #{} {:04X}@{:.0f},{:.0f}", i, texts[i].first_char, texts[i].x0,
                                  (texts[i].y0 + texts[i].y1) * 0.5f);
          }
        }
        static std::string logged_glyphs;
        if (glyphs != logged_glyphs) {
          REXLOG_INFO("ts3 mouse: frame {} texts, glyphs:{}", texts.size(), glyphs);
          logged_glyphs = glyphs;
        }
      }
    }
    // A menu counts as shown until half a second without one (its focus glyph blinks out while it moves).
    const bool has_list = now - list_seen < 500;
    g_menu_shown.store(has_list, std::memory_order_relaxed);
    const bool lmb = mnk::KeyDown("LMB");
    const bool esc = mnk::KeyDown("Escape");
    const bool carousel = !has_list && now - carousel_seen < 500;
    // Keys the game takes while a menu list or a picker is up (and while they are still held).
    const bool take = has_list || carousel || (taken && (lmb || esc));
    // Escape is back in a row menu, but stays START where the screen prompts START (the pause menu's
    // RESUME), so Escape opens and closes the pause menu; a held Escape keeps its role until let go.
    // A text prompting B and not START (a box's CANCEL, a popup's or picker's BACK; never the pause
    // menu's footer or play, run plan6c): Escape is B, also over the dimmed pause menu behind a box.
    const bool back_box = now - back_prompt_seen < 500;
    UpdateCursor(has_list || carousel || back_box);
    const bool take_escape = esc ? escape_taken : ((has_list && !list.start_prompt) || back_box);
    if (take != taken) {
      mnk::TakeKey("LMB", take);
      taken = take;
    }
    if (take_escape != escape_taken) {
      mnk::TakeKey("Escape", take_escape);
      escape_taken = take_escape;
    }
    const bool lmb_edge = lmb && !lmb_was, esc_edge = esc && !esc_was;
    lmb_was = lmb;
    esc_was = esc;
    if (!has_list) {
      list = {};
      click_pending = false;
      target = -1;
      if (esc_edge && escape_taken) {
        press(X_INPUT_GAMEPAD_B, now);  // a box's CANCEL
      }
      if (!carousel) {
        steps = 0;
        continue;
      }
      float cpx = 0, cpy = 0, caspect = 16.0f / 9.0f;
      if (lmb_edge && mnk::PointerInWindow(&cpx, &cpy, &caspect)) {
        const float window_h_units =
            caspect > 16.0f / 9.0f ? 480.0f : 480.0f * (16.0f / 9.0f) / caspect;
        const float u = (cpx - 0.5f) * window_h_units * caspect;
        const float v = (0.5f - cpy) * window_h_units;
        if (carousel_players) {
          // The players stand about 125 units apart, from y +175 (heads) to -160 (the name bar).
          if (v > -160.0f && v < 190.0f) {
            const int k = std::clamp(int(std::lround(u / 125.0f)), -4, 4);
            if (k == 0) {
              steps = 0;
              press(X_INPUT_GAMEPAD_A, now);
            } else {
              steps = k;
            }
          }
        } else if (v > -145.0f && v < -55.0f && std::fabs(u) > 228.0f && std::fabs(u) < 275.0f) {
          steps = u < 0 ? -1 : 1;  // the strip's arrows
        } else if (v > -40.0f && v < 180.0f && std::fabs(u) < 280.0f) {
          steps = 0;
          press(X_INPUT_GAMEPAD_A, now);  // the venue picture
        }
        if (REXCVAR_GET(ts3_menu_mouse_log)) {
          REXLOG_INFO("ts3 mouse: {} picker click at {:.0f},{:.0f}: {} steps",
                      carousel_players ? "player" : "venue", u, v, steps);
        }
      }
      if (steps && !release_at && now >= quiet_until) {
        press(steps < 0 ? rex::input::X_INPUT_GAMEPAD_DPAD_LEFT : rex::input::X_INPUT_GAMEPAD_DPAD_RIGHT, now);
        steps += steps < 0 ? 1 : -1;
      }
      continue;
    }

    // Pointer in frame units.
    float px = 0, py = 0, aspect = 16.0f / 9.0f;
    int hover = -1;
    bool moved = false;
    if (mnk::PointerInWindow(&px, &py, &aspect)) {
      moved = have_pointer && (px != last_px || py != last_py);
      have_pointer = true;
      last_px = px;
      last_py = py;
      // 0..1 of the window -> frame units: the 16:9 picture fits inside the window (bars at the sides
      // of a wider window, above and below a taller one); the frame is 480 units tall.
      const float window_h_units = aspect > 16.0f / 9.0f ? 480.0f : 480.0f * (16.0f / 9.0f) / aspect;
      const float u = (px - 0.5f) * window_h_units * aspect;
      const float v = (0.5f - py) * window_h_units;
      hover = RowAt(list, u, v);
    }
    if (REXCVAR_GET(ts3_menu_mouse_log) &&
        (list.rows.size() != logged_rows || list.focus != logged_focus || hover != logged_hover)) {
      REXLOG_INFO("ts3 mouse: list {} rows, focus {}, hover {}, pointer {:.3f} {:.3f}", list.rows.size(),
                  list.focus, hover, px, py);
      logged_rows = list.rows.size();
      logged_focus = list.focus;
      logged_hover = hover;
    }

    if (esc_edge && escape_taken) {
      click_pending = false;
      target = -1;
      press(X_INPUT_GAMEPAD_B, now);
      continue;
    }
    // A target: the row clicked, or the row the pointer moved onto; kept until reached (4 s at most).
    if (lmb_edge && hover >= 0) {
      click_pending = true;
      target = hover;
      target_since = now;
    } else if (moved && hover >= 0 && hover != target) {
      target = hover;
      target_since = now;
    }
    if (target >= int(list.rows.size()) || now - target_since > 4000) {
      target = -1;
      click_pending = false;
    }
    if (target < 0 || release_at || now < quiet_until || list_seen < now - 50) {
      continue;
    }
    if (target != list.focus) {
      press(target > list.focus ? X_INPUT_GAMEPAD_DPAD_DOWN : X_INPUT_GAMEPAD_DPAD_UP, now);
    } else if (click_pending) {
      // A only once the game's focus has sat on the row for a few frames after the last move.
      if (stable_frames >= 3 && list_frame > frame_at_press + 3) {
        click_pending = false;
        target = -1;
        // A value row (left / right arrows) steps its value; any other row is picked with A.
        press(list.value_row ? rex::input::X_INPUT_GAMEPAD_DPAD_RIGHT : X_INPUT_GAMEPAD_A, now);
      }
    } else {
      target = -1;
    }
  }
}

}  // namespace

bool MenuShown() {
  return g_menu_shown.load(std::memory_order_relaxed);
}

bool MenuMouseEnabled() {
  return REXCVAR_GET(ts3_menu_mouse);
}

void SetMenuCursorSwitch(std::function<void(bool)> show) {
  static bool set = false;
  if (set) {
    return;
  }
  set = true;
  g_show_cursor = std::move(show);
  std::call_once(g_thread_once, [] { std::thread(Loop).detach(); });
}

void OnTextDrawn(DrawnText text) {
  std::call_once(g_thread_once, [] { std::thread(Loop).detach(); });
  std::lock_guard lock(g_mutex);
  // A node drawn again starts the next frame.
  const bool again = std::any_of(g_building.begin(), g_building.end(),
                                 [&](const DrawnText& t) { return t.node == text.node; });
  if (again || g_building.size() > 400) {
    g_frame.texts.swap(g_building);
    g_frame.time = Clock::now();
    ++g_frame_count;
    g_building.clear();
  }
  g_building.push_back(std::move(text));
}

}  // namespace ts3
