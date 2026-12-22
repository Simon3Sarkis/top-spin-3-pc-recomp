// topspin3 - PC SETTINGS and EXIT GAME in the game's own menus (owner's priority 3).
//
// The menus are RUI scenes: Lua 5.0 chunks from the archives, run by the game's Lua. The port
// runs its own Lua (no game data) in the same state after a scene activates.
//
// Game functions used (Top Spin 3 disc, default.xex 8CE027F3...):
//   sub_82731998  lua_load(L, reader, data, chunkname)
//   sub_8272CCA0  lua_dostring(L, s): load s and call it; returns the status (0 = ok)
//   sub_822DEF58  scene activate: runs "$<scene>.OnActivate" (the name is *(scene + 96))
//   sub_822DF018  scene deactivate: runs "$<scene>.OnDeactivate"; byte +118 of the scene = not shown
//   sub_82724848  luaD_pcall(L, f, ud, oldtop, errfunc); with f = 0x8272F898 (f_call) and
//                 ud = {func, nresults} it is lua_pcall (inlined in the game)

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#ifdef _WIN32
#include <windows.h>
#endif
#include <functional>
#include <iterator>
#include <mutex>
#include <set>
#include <unordered_map>
#include <string>
#include <vector>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/input/active_device.h>
#include <rex/input/input_system.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>

#include "generated/default/topspin3_init.h"
#include "topspin3_menu.h"
#include "topspin3_widescreen.h"
#include "topspin3_mouse.h"
#include "topspin3_pause.h"
#include "topspin3_pc_settings.h"

REXCVAR_DEFINE_BOOL(ts3_lua_trace, false, "Top Spin 3",
                    "Research: log the Lua states and chunk names the game loads, and each scene "
                    "that activates")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);
REXCVAR_DEFINE_BOOL(ts3_pc_menu_rows, true, "Top Spin 3",
                    "PC SETTINGS and EXIT GAME rows in the main menu (under OPTIONS): the game's "
                    "own buttons, text and OK / CANCEL popup. Off = the console's rows")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);
REXCVAR_DEFINE_BOOL(ts3_pc_pause_rows, false, "Top Spin 3/Debug",
                    "Experimental: add PC SETTINGS and EXIT GAME rows in the in-match pause menu "
                    "(default off: SInGame only has four baked row bars and no game-drawn PC SETTINGS "
                    "page)")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);
REXCVAR_DEFINE_STRING(ts3_lua_layout, "", "Top Spin 3",
                      "Research: 'chunk name:@file' runs the file's Lua in a layout chunk's state "
                      "right after the chunk ran (before the game reads its SceneData)")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);
REXCVAR_DEFINE_STRING(ts3_lua_test, "", "Top Spin 3",
                      "Research: 'Scene:lua source' runs the source in the game's UI Lua after "
                      "that scene activates")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);

namespace {

std::mutex g_mutex;
ts3::MenuActions g_actions;  // under g_mutex

// PC SETTINGS pages: the text each of the OPTIONS value lists shows (its node -> the choice), set by
// the port's Lua (print "ts3:pcv <node> <text>"); the draw hook writes it over the placeholder.
std::mutex g_pc_mutex;
std::unordered_map<uint32_t, std::string> g_pc_values;  // under g_pc_mutex
std::atomic<bool> g_pc_values_any{false};
// TS3PcLater, due then in that state (under g_pc_mutex).
std::atomic<bool> g_pc_later_any{false};
uint32_t g_pc_later_state = 0;
std::chrono::steady_clock::time_point g_pc_later_at;

// The pages' data for the port's Lua: TS3PcData = {{title=, rows={{key=, label=, index=, restart=,
// choices={...}}}}}. The texts are the game's capitals (no quotes or backslashes).
std::string PcDataLua() {
  std::string lua = "TS3PcData = {";
  for (const ts3::PcPage& page : ts3::PcPages()) {
    lua += fmt::format("{{title=\"{}\", rows={{", page.title);
    for (const ts3::PcRow& row : page.rows) {
      lua += fmt::format("{{key=\"{}\", label=\"{}\", index={}, restart={}, choices={{", row.key, row.label,
                         row.index, row.restart ? "true" : "false");
      for (const std::string& c : row.choices) {
        lua += fmt::format("\"{}\",", c);
      }
      lua += "}},";
    }
    lua += "}},";
  }
  lua += "}";
  return lua;
}
std::set<uint32_t> g_states;
// The Lua state the UI scenes were loaded into (the last state a chunk named like a scene went to).
uint32_t g_ui_state = 0;

std::string GuestString(uint8_t* base, uint32_t address, size_t max = 200) {
  if (!address) {
    return {};
  }
  const char* p = reinterpret_cast<const char*>(base + address);
  return std::string(p, strnlen(p, max));
}

// Runs `code` with lua_dostring in state `L` on this guest thread. Returns the status.
uint32_t RunLua(PPCContext& ctx, uint8_t* base, uint32_t L, const std::string& code) {
  const auto r1 = ctx.r1, r3 = ctx.r3, r4 = ctx.r4;
  // Short code goes on the guest stack; longer (the PC SETTINGS pages, ~10 KB) on the heap.
  const bool heap = code.size() > 2048;
  const uint32_t frame = heap ? 64 : (uint32_t(code.size()) + 1 + 64 + 15) & ~15u;
  ctx.r1.u64 = r1.u32 - frame;
  REX_STORE_U32(ctx.r1.u32, r1.u32);
  const uint32_t text =
      heap ? rex::system::kernel_memory()->SystemHeapAlloc(uint32_t(code.size()) + 1) : ctx.r1.u32 + 48;
  if (!text) {
    ctx.r1 = r1;
    return 98;
  }
  std::memcpy(base + text, code.c_str(), code.size() + 1);
  ctx.r3.u64 = L;
  ctx.r4.u64 = text;
  sub_8272CCA0(ctx, base);
  const uint32_t status = ctx.r3.u32;
  ctx.r1 = r1, ctx.r3 = r3, ctx.r4 = r4;
  if (heap) {
    rex::system::kernel_memory()->SystemHeapFree(text);
  }
  return status;
}

// lua_pcall(L, 0, 0, 0) on the function at the top of L's stack. Returns the status.
uint32_t CallTop(PPCContext& ctx, uint8_t* base, uint32_t L) {
  const auto r1 = ctx.r1;
  ctx.r1.u64 = r1.u32 - 96;
  REX_STORE_U32(ctx.r1.u32, r1.u32);
  const uint32_t call = ctx.r1.u32 + 80;
  const uint32_t func = REX_LOAD_U32(L + 12) - 16;
  REX_STORE_U32(call, func);
  REX_STORE_U32(call + 4, 0);
  ctx.r3.u64 = L;
  ctx.r4.u64 = 0x8272F898;
  ctx.r5.u64 = call;
  ctx.r6.u64 = func - REX_LOAD_U32(L + 32);
  ctx.r7.u64 = 0;
  sub_82724848(ctx, base);
  const uint32_t status = ctx.r3.u32;
  ctx.r1 = r1;
  return status;
}

std::string ReadSource(const std::string& code) {
  if (code.empty() || code[0] != '@') {
    return code;
  }
  std::string text;
  if (std::FILE* file = std::fopen(code.c_str() + 1, "rb")) {
    char buffer[4096];
    for (size_t n; (n = std::fread(buffer, 1, sizeof(buffer), file)) > 0;) {
      text.append(buffer, n);
    }
    std::fclose(file);
  }
  return text;
}

// ---- PC SETTINGS and EXIT GAME rows -----------------------------------------------------------
// A menu scene is two chunks. The layout chunk (scenes/<scene>.sceneData) builds SceneData: a node
// graph (Lua tables; each row is a node with a template under it, e.g. TButton) and ControlData, a
// binary tree that names the controls and ties each to a node (tools/controldata.py reads it). The
// scene chunk (scenes/<scene>.scene) gives every control an id (Scenes.<scene>.Controls, keyed by
// the path "Row|Part|Part") and a property table (ControlsInfo[id]). Two rows are added as copies of
// the last stock row, with new ids (above the stock ones, in tree order) and new nodes. The new
// nodes are children of that row's node, so they move, fade and hide with it. Node numbers follow
// the graph in depth-first order: the new nodes come right after the source row's, and every later
// node moves up by four.

struct MenuPatch {
  const char* scene;
  const char* source_row;   // the stock row copied (the one above the new rows)
  uint32_t source_node;     // its node (the parent of the new rows)
  uint32_t last_node;       // the last node under it (its template); the new nodes follow
  uint32_t max_id;          // the highest stock id; the new ids follow
  uint32_t row_ids;         // ids in the source row's tree
  const char* rows[2];      // the new rows' names: PC SETTINGS, EXIT GAME
  const char* first_row;    // the top row (Up from it goes to EXIT GAME)
  const char* parent_path;  // Lua path of the source row's node in SceneData
  const char* parent_name;
  const char* text;         // the template's label control
  const char* tmpl;         // the template ($TButton, $TIGSettingButton)
  bool template_activate;   // the scene's OnActivate runs <template>.OnActivate for each row
  int closed_action;        // Scenes.<scene>.__Action_<n>(self, Name, Value): tracked requests
  float step;               // row spacing (layout units, downward)
  const char* row_type;     // the new rows' node type, as the source row's node
};

constexpr uint32_t kNewNodes = 4;

REXCVAR_DEFINE_BOOL(ts3_pause_rows_panel, false, "Top Spin 3/Debug",
                    "Research (with ts3_pc_pause_rows): the pause panel grows for the two new rows (a white "
                    "bar each, the corner pieces and the B / START line two rows lower)")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);
REXCVAR_DEFINE_BOOL(ts3_pause_rows_panel_corners, true, "Top Spin 3/Debug",
                    "Research (with ts3_pause_rows_panel): the corner pieces move down too")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);

// The pause panel for the new rows: group2 (the panel's meshes: its bars, MapInGame9 / 14 / 15 / 16, and
// corner pieces) gets two frame nodes, one and two rows lower, after its last child (MapInGame7, node
// 17); the first holds a copy of EXIT MATCH's bar (MapInGame16), the second another and copies of the
// corner pieces (MapInGame13, 12, 7), whose originals hide. Every node after 17 moves up by those.
// Tried and wrong: the copies under the new rows' own nodes, before the template (panel1: the game
// stopped as the pause scene was built) and after it (panel2-panel4: nothing drawn, whatever their names;
// a row draws its template only).
constexpr uint32_t kPanelCorners = 3;
constexpr uint32_t kPanelAfter = 17;  // group2's last node (MapInGame7)
uint32_t PanelCorners() { return REXCVAR_GET(ts3_pause_rows_panel_corners) ? kPanelCorners : 0; }
bool PausePanel(const MenuPatch& p) {
  return std::string(p.scene) == "SInGame" && REXCVAR_GET(ts3_pause_rows_panel);
}
uint32_t PanelNodes(const MenuPatch& p) { return PausePanel(p) ? 4 + PanelCorners() : 0; }
uint32_t NewNodes(const MenuPatch&) { return kNewNodes; }
// A new row's node in the final numbering.
uint32_t NewRowNode(const MenuPatch& p, uint32_t row) { return p.last_node + PanelNodes(p) + 1 + row * 2; }

// SMainMenu (Exhibition.arc): OPTIONS is Button8, node 21 (Color_Button8) with TButton 22; ids
// 1..250. Its eight rows are spaced closer (19.4 instead of 21.9) so ten fit the panel.
// SInGame (each venue's archive): EXIT MATCH is Button6, node 28 (a Node) with TIGSettingButton 29;
// ids 1..62. The rows are 23.28 apart; the B / START line under the menu moves down two rows.
constexpr MenuPatch kMenuPatches[] = {
    {"SMainMenu", "Button8", 21, 22, 250, 6, {"Button9", "Button10"}, "Button1",
     "SceneData.Graph.Children[2].Children[4].Children[1].Children[1].Children[1]",
     "Color_Button8", "BouttonText", "$TButton", false, 173, 19.4f, "Color"},
    {"SInGame", "Button6", 28, 29, 62, 12, {"Button7", "Button8"}, "Button3",
     "SceneData.Graph.Children[2].Children[1].Children[1].Children[7].Children[1]", "Button6",
     "BouttonName", "$TIGSettingButton", false, 83, 23.28f, "Node"},
};

// The main menu's pack, for its TButton keys (REX_HOOK_RAW(sub_82814E10)).
std::atomic<bool> g_mainmenu_layout_patched{false};
std::atomic<uint32_t> g_mainmenu_pack{0};
std::atomic<bool> g_pause_layout_patched{false};
std::atomic<uint32_t> g_pause_pack{0};

bool PatchEnabled(const MenuPatch& p) {
  return REXCVAR_GET(ts3_pc_menu_rows) &&
         (std::string(p.scene) != "SInGame" || REXCVAR_GET(ts3_pc_pause_rows));
}

const MenuPatch* PatchForChunk(const std::string& chunk, const char* suffix) {
  for (const auto& p : kMenuPatches) {
    if (PatchEnabled(p) && chunk == std::string("scenes/") + p.scene + suffix) {
      return &p;
    }
  }
  return nullptr;
}

// The new controls of each patched scene (path, id), from its layout chunk, for its scene chunk.
std::vector<std::pair<std::string, uint32_t>> g_new_controls[std::size(kMenuPatches)];  // g_mutex

struct ControlEntry {
  std::string name;
  uint32_t id = 0xFFFFFFFF, flags = 0, node_ref = 0xFFFFFFFF, extra = 0;
  std::vector<ControlEntry> kids;
};

uint32_t Be32(const uint8_t* p) {
  return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
}
void PutBe32(std::vector<uint8_t>& out, uint32_t v) {
  for (int shift = 24; shift >= 0; shift -= 8) {
    out.push_back(uint8_t(v >> shift));
  }
}

// Entry: u32 name length, the name padded to 4, u32 id (FFFFFFFF = none), u32 flags, u32 node
// reference (node << 16 | template child; FFFF = the node itself; FFFFFFFF for a component such as
// Interaction), u32 extra only when the template child is set, u32 child count, the children.
bool ParseControl(const std::vector<uint8_t>& b, size_t& pos, ControlEntry& e, int depth) {
  if (depth > 16 || pos + 4 > b.size()) {
    return false;
  }
  const uint32_t n = Be32(&b[pos]);
  if (n > 256 || pos + 4 + ((n + 3) & ~3u) + 16 > b.size()) {
    return false;
  }
  e.name.assign(reinterpret_cast<const char*>(&b[pos + 4]), n);
  pos += 4 + ((n + 3) & ~3u);
  e.id = Be32(&b[pos]);
  e.flags = Be32(&b[pos + 4]);
  e.node_ref = Be32(&b[pos + 8]);
  pos += 12;
  if ((e.node_ref & 0xFFFF) != 0xFFFF) {
    if (pos + 8 > b.size()) {
      return false;
    }
    e.extra = Be32(&b[pos]);
    pos += 4;
  }
  const uint32_t count = Be32(&b[pos]);
  pos += 4;
  if (count > 256) {
    return false;
  }
  e.kids.resize(count);
  for (auto& kid : e.kids) {
    if (!ParseControl(b, pos, kid, depth + 1)) {
      return false;
    }
  }
  return true;
}

void WriteControl(std::vector<uint8_t>& out, const ControlEntry& e) {
  PutBe32(out, uint32_t(e.name.size()));
  out.insert(out.end(), e.name.begin(), e.name.end());
  out.resize(out.size() + (((e.name.size() + 3) & ~size_t(3)) - e.name.size()), 0);
  PutBe32(out, e.id);
  PutBe32(out, e.flags);
  PutBe32(out, e.node_ref);
  if ((e.node_ref & 0xFFFF) != 0xFFFF) {
    PutBe32(out, e.extra);
  }
  PutBe32(out, uint32_t(e.kids.size()));
  for (const auto& kid : e.kids) {
    WriteControl(out, kid);
  }
}

uint32_t NodeOf(const ControlEntry& e) { return e.node_ref >> 16; }
bool HasNode(const ControlEntry& e) { return e.node_ref != 0xFFFFFFFF && NodeOf(e) != 0xFFFF; }

// Calls f(entry, path) for the entry and everything under it, depth first.
void Walk(ControlEntry& e, const std::string& path,
          const std::function<void(ControlEntry&, const std::string&)>& f) {
  const std::string here = path.empty() ? e.name : path + "|" + e.name;
  f(e, here);
  for (auto& kid : e.kids) {
    Walk(kid, here, f);
  }
}

// The ControlData string with the two rows added and the later nodes renumbered, and the new
// controls (path, id) in `added`. Empty if the blob isn't the one expected.
std::vector<uint8_t> AddMenuControls(const std::vector<uint8_t>& blob, const MenuPatch& p,
                                     std::vector<std::pair<std::string, uint32_t>>& added) {
  if (blob.size() < 8) {
    return {};
  }
  const uint32_t total = Be32(&blob[0]), top = Be32(&blob[4]);
  std::vector<ControlEntry> roots(top);
  size_t pos = 8;
  uint32_t max_id = 0;
  for (auto& root : roots) {
    if (!ParseControl(blob, pos, root, 0)) {
      return {};
    }
    Walk(root, "", [&](ControlEntry& e, const std::string&) {
      if (e.id != 0xFFFFFFFF) {
        max_id = std::max(max_id, e.id);
      }
    });
  }
  ControlEntry* source = nullptr;
  for (auto& root : roots) {
    if (root.name == p.source_row) {
      source = &root;
    }
  }
  if (pos != blob.size() || !source || max_id != p.max_id || NodeOf(*source) != p.source_node) {
    return {};
  }
  uint32_t entries = 0, ids = 0;
  bool one_node = true;
  Walk(*source, "", [&](ControlEntry& e, const std::string&) {
    ++entries;
    ids += e.id != 0xFFFFFFFF;
    one_node &= !HasNode(e) || NodeOf(e) == p.source_node;
  });
  if (!one_node || ids != p.row_ids) {
    return {};
  }
  const ControlEntry stock = *source;
  std::vector<uint8_t> out;
  PutBe32(out, total + 2 * entries);
  PutBe32(out, top + 2);
  for (auto& root : roots) {
    Walk(root, "", [&](ControlEntry& e, const std::string&) {
      if (HasNode(e) && NodeOf(e) > p.last_node) {
        e.node_ref += (NewNodes(p) + PanelNodes(p)) << 16;
      } else if (HasNode(e) && PanelNodes(p) && NodeOf(e) > kPanelAfter) {
        e.node_ref += PanelNodes(p) << 16;
      }
    });
    WriteControl(out, root);
  }
  added.clear();
  uint32_t next_id = p.max_id + 1;
  for (uint32_t row = 0; row < 2; ++row) {
    ControlEntry e = stock;
    e.name = p.rows[row];
    const uint32_t node = NewRowNode(p, row);
    Walk(e, "", [&](ControlEntry& c, const std::string& path) {
      if (HasNode(c)) {
        c.node_ref = node << 16 | (c.node_ref & 0xFFFF);
      }
      if (c.id != 0xFFFFFFFF) {
        c.id = next_id++;
        added.emplace_back(path, c.id);
      }
    });
    WriteControl(out, e);
  }
  return out;
}

// Lua source for a string of these bytes ("\ddd" escapes).
std::string LuaBytes(const uint8_t* p, size_t n) {
  std::string s = "\"";
  for (size_t i = 0; i < n; ++i) {
    s += fmt::format("\\{:03d}", p[i]);
  }
  return s + "\"";
}

REXCVAR_DEFINE_BOOL(ts3_hide_achievements, true, "Top Spin 3",
                    "Hide OPTIONS > ACHIEVEMENTS (it only opens the system's achievements view)");

// A node's PositioningInfo: translate x y z, scale x y z, then six zeros (48 bytes).
std::string NodePosition(float x, float y, float scale = 1) {
  const float values[12] = {x, y, 0, scale, scale, scale, 0, 0, 0, 0, 0, 0};
  uint8_t bytes[48];
  for (int i = 0; i < 12; ++i) {
    uint32_t v;
    std::memcpy(&v, &values[i], 4);
    bytes[i * 4] = uint8_t(v >> 24), bytes[i * 4 + 1] = uint8_t(v >> 16);
    bytes[i * 4 + 2] = uint8_t(v >> 8), bytes[i * 4 + 3] = uint8_t(v);
  }
  return LuaBytes(bytes, 48);
}

// Port Lua for the layout chunk's state (no libraries there: plain table work).
std::string MenuLayoutLua(const MenuPatch& p) {
  std::string lua = fmt::format(R"LUA(
local p = {path}
local t = p.Children[1]
if p.Name ~= "{name}" or p.NodeNumber ~= {node} or p.ChildrenCount ~= 1 or t.NodeNumber ~= {last} then
  error("{scene} layout is not the one expected")
end
local function renumber(n)
  if n.NodeNumber and n.NodeNumber > {last} then n.NodeNumber = n.NodeNumber + {shift} end
  local kids = n.Children
  if kids then
    local i = 1
    while kids[i] do renumber(kids[i]); i = i + 1 end
  end
end
renumber(SceneData.Graph)
local pos = {{ {pos1}, {pos2} }}
local rows = {{ "{row1}", "{row2}" }}
local i = 1
while i <= 2 do
  local node = {last} + 1 + (i - 1) * {stride}
  p.Children[i + 1] = {{ Name = "{prefix}" .. rows[i], NodeNumber = node, Type = "{type}",
    Flags = t.Flags, Visible = true, Color = {color}, ChildrenCount = 1,
    PositioningInfo = pos[i],
    Children = {{ {{ Name = "PC" .. rows[i] .. ":Menu", NodeNumber = node + 1, Type = "Template",
      TemplateName = t.TemplateName, Flags = t.Flags, ChildrenCount = 0,
      PositioningInfo = t.PositioningInfo, ChangedAttributes = t.ChangedAttributes }} }} }}
  i = i + 1
end
p.ChildrenCount = 3
SceneData.NodeCount = SceneData.NodeCount + {shift}
local types = SceneData.NodeTypes[t.Flags]
types.{type} = (types.{type} or 0) + 2
types.Template = (types.Template or 0) + 2
)LUA",
                                fmt::arg("path", p.parent_path), fmt::arg("name", p.parent_name),
                                fmt::arg("node", p.source_node), fmt::arg("last", p.last_node),
                                fmt::arg("scene", p.scene), fmt::arg("shift", NewNodes(p)),
                                fmt::arg("stride", 2),
                                fmt::arg("pos1", NodePosition(0, -p.step)),
                                fmt::arg("pos2", NodePosition(0, -2 * p.step)),
                                fmt::arg("row1", p.rows[0]), fmt::arg("row2", p.rows[1]),
                                fmt::arg("type", p.row_type),
                                fmt::arg("prefix", std::string(p.row_type) == "Color" ? "Color_" : ""),
                                fmt::arg("color", std::string(p.row_type) == "Color" ? "{ 1, 1, 1, 1 }"
                                                                                     : "nil"));
  if (std::string(p.scene) == "SMainMenu") {
    // The eight stock rows closer together, from the first row's place (y -20.82).
    lua += "local g = SceneData.Graph.Children[2].Children[4].Children[1].Children[1]\n"
           "if g.Name == \"Color_Buttons\" and g.ChildrenCount == 8 then\n";
    for (int i = 0; i < 8; ++i) {
      lua += fmt::format("  g.Children[{}].PositioningInfo = {}\n", 8 - i,
                         NodePosition(-37.3341f, -20.8205f - p.step * float(i)));
    }
    lua += "end\n";
    if (REXCVAR_GET(ts3_hide_achievements)) {
      // OPTIONS: CREDITS (row 8) in ACHIEVEMENTS' place (row 7, hidden at activation), so no gap.
      lua += R"LUA(
local found = {}
local function find(n)
  if n.Name == "ButtonOption_7" or n.Name == "ButtonOption_8" then found[n.Name] = n end
  local kids = n.Children
  if kids then
    local i = 1
    while kids[i] do find(kids[i]); i = i + 1 end
  end
end
find(SceneData.Graph)
local r7, r8 = found.ButtonOption_7, found.ButtonOption_8
if r7 and r8 and r7.PositioningInfo then
  r8.PositioningInfo = r7.PositioningInfo
end
)LUA";
    }
  } else if (std::string(p.scene) == "SInGame") {
    // The B / START line (stock y -10) two rows lower.
    lua += fmt::format(
        "local b = SceneData.Graph.Children[2].Children[1].Children[1].Children[8]\n"
        "if b.Name == \"Color_BackButtonText\" then b.PositioningInfo = {} end\n",
        NodePosition(0, -10 - 2 * p.step));
    // The text under it moves too (its node, stock (-69.86, -46.69) at scale 0.4: the line's own
    // node keeps its stock place in pborrow1, so something sets it).
    lua += fmt::format(
        "local bt = b.Children[1]\n"
        "if bt.Name == \"BackButtonText\" then bt.PositioningInfo = {} end\n",
        NodePosition(-69.86321f, -46.69073f - 2 * p.step, 0.4f));
    if (PausePanel(p)) {
      lua += fmt::format(R"LUA(
local g1 = SceneData.Graph.Children[2].Children[1].Children[1]
local g2 = g1.Children[1].Children[1]
if g2.Name ~= "group2" or g2.ChildrenCount ~= 10 or g2.Children[10].NodeNumber ~= {after} then
  error("SInGame panel is not the one expected")
end
local mesh = {{}}
local i = 1
while g2.Children[i] do mesh[g2.Children[i].Name] = g2.Children[i]; i = i + 1 end
local corners = {{ "MapInGame13", "MapInGame12", "MapInGame7" }}
if not mesh.MapInGame16 then error("SInGame panel has no MapInGame16") end
i = 1
while i <= 3 do
  if not mesh[corners[i]] then error("SInGame panel has no " .. corners[i]) end
  i = i + 1
end
-- The rows' code ran first: every node after group2's last one moves up by the panel's nodes.
local function renumber(n)
  if n.NodeNumber and n.NodeNumber > {after} then n.NodeNumber = n.NodeNumber + {count} end
  local kids = n.Children
  if kids then
    local k = 1
    while kids[k] do renumber(kids[k]); k = k + 1 end
  end
end
renumber(SceneData.Graph)
local function copy(n, number)
  return {{ Name = "PC" .. n.Name .. "_" .. number, NodeNumber = number, Type = n.Type, MeshName = n.MeshName,
    Flags = n.Flags, Visible = true, ChildrenCount = 0, PositioningInfo = n.PositioningInfo,
    TexturePositioningInfo = n.TexturePositioningInfo }}
end
local pos = {{ {pos1}, {pos2} }}
local number = {after} + 1
i = 1
while i <= 2 do
  local frame = {{ Name = "PCPanel" .. i, NodeNumber = number, Type = "Node", Flags = g2.Flags,
    Visible = true, ChildrenCount = 1, PositioningInfo = pos[i], Children = {{}} }}
  local types = SceneData.NodeTypes[g2.Flags]
  types.Node = (types.Node or 0) + 1
  frame.Children[1] = copy(mesh.MapInGame16, number + 1)
  types = SceneData.NodeTypes[mesh.MapInGame16.Flags]
  types.Mesh = (types.Mesh or 0) + 1
  number = number + 2
  if i == 2 then
    local k = 1
    while k <= {corners} do
      local c = mesh[corners[k]]
      frame.Children[k + 1] = copy(c, number)
      types = SceneData.NodeTypes[c.Flags]
      types.Mesh = (types.Mesh or 0) + 1
      c.Visible = false
      number = number + 1
      k = k + 1
    end
    frame.ChildrenCount = 1 + {corners}
  end
  g2.Children[10 + i] = frame
  i = i + 1
end
g2.ChildrenCount = 12
SceneData.NodeCount = SceneData.NodeCount + {count}
if number ~= {after} + 1 + {count} or p.Children[2].NodeNumber ~= {row1} then
  error("SInGame panel numbering is not the one expected")
end
)LUA",
                         fmt::arg("after", kPanelAfter), fmt::arg("count", PanelNodes(p)),
                         fmt::arg("pos1", NodePosition(0, -p.step)), fmt::arg("pos2", NodePosition(0, -2 * p.step)),
                         fmt::arg("row1", NewRowNode(p, 0)), fmt::arg("corners", PanelCorners()));
    }
  }
  return lua;
}

// Port Lua for the UI state, after the scene chunk ran: the new controls' ids (as the layout
// chunk's ControlData gave them) and empty property tables.
std::string MenuSceneLua(const MenuPatch& p,
                         const std::vector<std::pair<std::string, uint32_t>>& added) {
  std::string lua = fmt::format(
      "local s = Scenes.{0}\n"
      "local c, info = s.Controls, s.ControlsInfo\n"
      "if c.{1} == nil or c.{2} ~= nil then error(\"{0} controls are not the ones expected\") end\n",
      p.scene, p.source_row, p.rows[0]);
  for (const auto& [path, id] : added) {
    lua += fmt::format("c[\"{}\"] = {}\ninfo[{}] = {{}}\n", path, id, id);
  }
  return lua;
}

// Port Lua for the UI state each time the scene activates (its OnActivate sets the stock rows'
// actions again): actions, text and the way between the rows. Action strings are Lua, run by the
// game's input dispatcher; print("ts3:...") reaches the host (the print hook). The game's pieces:
//   text id 250728533 '{0}' + SetTextValue: the row's text (English, as other PC-only text)
//   message box database -788260004, fields as SEPlayerSelect's exit question sets them:
//     1341862823 = 871059276 and -1931541975 = -952752284 (OK / CANCEL), 569766696 = title
//     the warning title (-247547348), -122764471 = the exit question (1224334358);
//     PushLayer("SMessageBox") shows it; MessageBox_Closed reaches the scene's tracking action
//     (Name, Value); field -1967890647 = -684271315 is OK, as the game's own code reads it.
// OPTIONS > ACHIEVEMENTS only opens the system's achievements view, which the PC build doesn't have
// (owner, 2026-12-19: hide rows that only open Xbox LIVE screens). Hidden, CREDITS closes up under
// DEFAULT CPU LEVEL; Up / Down skip it.
constexpr const char* kHideAchievementsLua = R"LUA(
local hide = c["|ButtonOption7"]
local v6, i8 = c["|ButtonOption6|ValueList"], c["|ButtonOption8|Interaction"]
if hide and v6 and i8 then
  hide.visibility = false
  TS3AchievementsHidden = true
  v6.Down = "SetActiveControl('|ButtonOption8|Interaction', GetMasterPad())"
  i8.Up = "SetActiveControl('|ButtonOption6|ValueList', GetMasterPad())"
end
)LUA";

std::string MenuActivateLua(const MenuPatch& p) {
  std::string lua = fmt::format(R"LUA(
local s = Scenes.{scene}
local c = s.Controls
if c["|{row1}|Interaction"] == nil then return end
if not TS3MenuReady then
  TS3MenuReady = true
  function TS3PcSettings() print("ts3:settings") end
  local db = -788260004
  function TS3ExitGame()
    ExecuteAttributeRequest(db, 1, 1341862823):SetValueCKey(871059276)
    ExecuteAttributeRequest(db, 1, -1931541975):SetValueCKey(-952752284)
    ExecuteAttributeRequest(db, 1, 569766696):SetValueCKey(-247547348)
    ExecuteAttributeRequest(db, 1, -122764471):SetValueCKey(1224334358)
    TS3ExitAsked = true
    PushLayer("SMessageBox")
  end
  function TS3ExitAnswered()
    TS3ExitAsked = false
    local answer = ExecuteAttributeRequest(db, 1, -1967890647):GetValueCKey()
    print("ts3:exit answer " .. tostring(answer))
    if answer == -684271315 then print("ts3:quit") end
  end
end
if TS3Wrapped == nil then TS3Wrapped = {{}} end
if TS3Wrapped["{scene}"] ~= s then
  TS3Wrapped["{scene}"] = s
  local closed = s.__Action_{closed}
  s.__Action_{closed} = function(self, name, value)
    -- The box's "closed" flag (attribute -350708155) is set by its buttons and cleared when a box opens;
    -- both reach here, so only `true` is an answer (runs pa2, pa3: every box after the first reported
    -- closed as it opened, with the last box's answer).
    if name == "MessageBox_Closed" and TS3PcAsking then print("ts3:pc note box closed " .. tostring(value)) end
    if name == "MessageBox_Closed" and value ~= true and value ~= 1 then
      if TS3ExitAsked or TS3PcAsking then return end
    end
    if name == "MessageBox_Closed" and TS3ExitAsked then return TS3ExitAnswered() end
    if name == "MessageBox_Closed" and TS3PcAsking and TS3PcAnswered then return TS3PcAnswered() end
    return closed(self, name, value)
  end
end
local old = currentScene
currentScene = s
SetControlAction("|{row1}", "{tmpl}.ConfigureEvents")
SetControlAction("|{row2}", "{tmpl}.ConfigureEvents")
{activate}
c["|{row1}|{text}"].textCRC = 250728533
SetTextValue("|{row1}|{text}", "PC SETTINGS")
c["|{row2}|{text}"].textCRC = 250728533
SetTextValue("|{row2}|{text}", "EXIT GAME")
local function go(to) return "SetActiveControl('|" .. to .. "|Interaction', GetMasterPad())" end
local src = c["|{src}|Interaction"]
local r1, r2 = c["|{row1}|Interaction"], c["|{row2}|Interaction"]
src.Down = go("{row1}")
r1.Up = go("{src}")
r1.Down = go("{row2}")
r2.Up = go("{row1}")
r2.Down = go("{first}")
c["|{first}|Interaction"].Up = go("{row2}")
r1.BButton = src.BButton
r2.BButton = src.BButton
if src.Start ~= nil then
  r1.Start = src.Start
  r2.Start = src.Start
end
r1.AButton = "TS3PcSettings()"
r2.AButton = "TS3ExitGame()"
currentScene = old
)LUA",
                     fmt::arg("scene", p.scene), fmt::arg("row1", p.rows[0]),
                     fmt::arg("row2", p.rows[1]), fmt::arg("src", p.source_row),
                     fmt::arg("first", p.first_row), fmt::arg("text", p.text),
                     fmt::arg("tmpl", p.tmpl), fmt::arg("closed", p.closed_action),
                     fmt::arg("activate",
                              p.template_activate
                                  ? fmt::format("SetControlAction(\"|{0}\", \"{2}.OnActivate\")\n"
                                                "SetControlAction(\"|{1}\", \"{2}.OnActivate\")",
                                                p.rows[0], p.rows[1], p.tmpl)
                                  : std::string()));
  if (std::string(p.scene) == "SMainMenu" && REXCVAR_GET(ts3_hide_achievements)) {
    lua += kHideAchievementsLua;
  }
  return lua;
}

// PC SETTINGS drawn by the game (owner's priority 3, NOTES 28): port Lua for SMainMenu, run each time
// it activates, after MenuActivateLua. Two of the game's own row sets are used, nothing is added:
//   - the categories page is the main menu's rows, relabelled (DISPLAY, GRAPHICS ...), the rows not
//     needed hidden (a hidden row takes no room: the rest close up, run optr1). The categories end at
//     OPTIONS (Button8): back from OPTIONS the game focuses that row (a hidden one takes no focus: run
//     pcs2a). B on a page runs the row's stock back action (the slide) and, 0.9 s later, puts the
//     focus on the category left and the bar's name back (TS3PcLater, run by the host from the text
//     draw: the game focuses and names last, runs pcs4a-pcs9a); a page opened meanwhile cancels it;
//   - a category's page is the OPTIONS row set (ButtonOption2, 4, 5, 6: label `ValueLeft`, value list
//     `ValueList` with the game's arrows), opened by OPTIONS' own action, so the panel, the slide, the
//     arrows and the button bar are the game's. Up to four rows show; more scroll. Rows 1, 7, 8 are
//     hidden.
// The value lists' items stand for the setting's choices (a placeholder text, MappingName of a stock
// string; the host draws the choice there: ts3:pcv). An item's text is built once, when it is first
// drawn after its MappingName changed (run pcs3a: every page showed the first page's values), so each
// refill of a list swaps between two placeholder names (names no stock list uses: run pcs7a) and the
// items are built again with the choices of the moment; the host also sets the text's "changed" flag
// when the string it draws there changes (DrawTextSwapped). Setting a list's items or curSel runs its
// SelChange action, and the stock ones write the game's own options (run optp3: __Action_54 ...), so
// SelChange is the port's before items change, and the stock items are back before it is restored.
// Port functions take the control as a first argument when a value list calls them (run optq1); a
// port function as SelChange is never called (runs optr1, pcs1a), so every shown list's SelChange is
// SPEED UNITS' own ($SMainMenu.SelChange6337, whose Lua step is __Action_54, run optp3), and the port
// wraps that step: on a PC page it reports the change instead of writing the game's option.
const char kPcSettingsLua[] = R"LUA(
TS3Pc = {on = false, alt = {}, shown = {}}
TS3PcMainSaved = nil
TS3PcOptSaved = nil
if not TS3PcReady then
  TS3PcReady = true
  local SCENENAME = "|BottomBar|SceneName"
  local TEXT = 250728533
  local SLOTS = {2, 4, 5, 6}
  local OTHER = {1, 7, 8}
  -- Stock string names no OPTIONS list uses (the pause menu's camera names): a stock item of the same
  -- name would keep its stock text (run pcs7a: ANTI-ALIASING showed TV).
  local PLACEHOLDERS = {"CamTV", "CamZoom"}
  local function ctl() return Scenes.SMainMenu.Controls end
  -- Category i is main row catRow(i): the last one is OPTIONS' row (Button8).
  local function catRow(i) return "|Button" .. (8 - table.getn(TS3PcData) + i) end
  local function num(a, b) return tonumber(b) or tonumber(a) or 0 end
  local function hex(t) return string.sub(tostring(t.Node), 11) end
  local function sceneName(text)
    local sn = ctl()[SCENENAME]
    if sn == nil then return end
    sn.textCRC = TEXT
    SetTextValue(SCENENAME, text)
  end
  local function saveMain()
    if TS3PcMainSaved then return end
    local cc = ctl()
    local saved = {}
    for i = 1, 10 do
      local row = "|Button" .. i
      if cc[row] then
        local it = cc[row .. "|Interaction"]
        local tx = cc[row .. "|BouttonText"]
        saved[i] = {crc = tx.textCRC, up = it.Up, down = it.Down, a = it.AButton, b = it.BButton,
                    focus = it.Focus}
      end
    end
    saved.optionsA = cc["|Button8|Interaction"].AButton
    saved.scene = cc[SCENENAME] and cc[SCENENAME].textCRC
    TS3PcMainSaved = saved
  end
  local function restoreMain()
    local saved = TS3PcMainSaved
    if not saved then return end
    local cc = ctl()
    for i = 1, 10 do
      local v = saved[i]
      if v then
        local row = "|Button" .. i
        cc[row].visibility = true
        local it = cc[row .. "|Interaction"]
        it.Up = v.up
        it.Down = v.down
        it.AButton = v.a
        it.BButton = v.b
        it.Focus = v.focus
        if v.crc and v.crc ~= TEXT then cc[row .. "|BouttonText"].textCRC = v.crc end
      end
    end
    if saved.scene and cc[SCENENAME] then cc[SCENENAME].textCRC = saved.scene end
    TS3PcMainSaved = nil
  end
  local function saveOpt()
    if TS3PcOptSaved then return end
    local cc = ctl()
    local saved = {}
    for _, r in ipairs(SLOTS) do
      local row = "|ButtonOption" .. r
      local vl = cc[row .. "|ValueList"]
      saved[r] = {crc = cc[row .. "|ValueLeft"].textCRC, items = vl.Items, sel = vl.curSel,
                  selchange = vl.SelChange, up = vl.Up, down = vl.Down, b = vl.BButton,
                  x = vl.XButton, y = vl.YButton}
    end
    TS3PcOptSaved = saved
  end
  local function restoreOpt()
    local saved = TS3PcOptSaved
    if not saved then return end
    local cc = ctl()
    TS3Pc.filling = true
    for _, r in ipairs({1, 2, 4, 5, 6, 7, 8}) do
      cc["|ButtonOption" .. r].visibility = not (r == 7 and TS3AchievementsHidden)
    end
    for _, r in ipairs(SLOTS) do
      local row = "|ButtonOption" .. r
      local v = saved[r]
      local vl = cc[row .. "|ValueList"]
      vl.SelChange = saved[2].selchange
      vl.Items = v.items
      vl.curSel = v.sel
      vl.dirty = true
      vl.SelChange = v.selchange
      vl.Up = v.up
      vl.Down = v.down
      vl.BButton = v.b
      vl.XButton = v.x
      vl.YButton = v.y
      if v.crc then cc[row .. "|ValueLeft"].textCRC = v.crc end
    end
    TS3Pc.filling = false
    TS3PcOptSaved = nil
    print("ts3:pcv clear")
  end
  -- The bottom bar's button help on a page (the host draws it over the stock "B BACK").
  local function help()
    local h = ctl()["|BottomBar|ButtonHelp"]
    if h then print("ts3:pcv " .. hex(h) .. " {X} APPLY   {Y} DEFAULTS   {B} BACK") end
  end
  local function hint()
    local data = TS3Pc.page.rows[TS3Pc.top + TS3Pc.f]
    local text = "PC SETTINGS - " .. TS3Pc.page.title
    local n = table.getn(TS3Pc.page.rows)
    if n > TS3Pc.nvis then
      text = text .. "  (" .. (TS3Pc.top + 1) .. "-" .. (TS3Pc.top + TS3Pc.nvis) .. " OF " .. n .. ")"
    end
    if data and data.restart then text = text .. "  (APPLIES AT THE NEXT START)" end
    sceneName(text)
  end
  local function setItems(vl, data, k)
    TS3Pc.alt[k] = 3 - (TS3Pc.alt[k] or 1)
    local name = PLACEHOLDERS[TS3Pc.alt[k]]
    local items = {}
    for i = 1, table.getn(data.choices) do items[i] = {Id = 3000 + i, MappingName = name} end
    vl.Items = items
    TS3Pc.shown[k] = table.concat(data.choices, "|")
    vl.curSel = data.index
    vl.dirty = true
  end
  local function fill()
    local cc = ctl()
    TS3Pc.filling = true
    for k = 1, TS3Pc.nvis do
      local row = "|ButtonOption" .. SLOTS[k]
      local data = TS3Pc.page.rows[TS3Pc.top + k]
      cc[row .. "|ValueLeft"].textCRC = TEXT
      SetTextValue(row .. "|ValueLeft", data.label)
      local vl = cc[row .. "|ValueList"]
      print("ts3:pcv " .. hex(vl) .. " " .. data.choices[data.index + 1])
      setItems(vl, data, k)
    end
    TS3Pc.filling = false
  end
  -- The OPTIONS rows for category k's first page, filled while the categories are shown: opening a
  -- category runs the game's OPTIONS open action, whose slide shows the rows for ~1 s before
  -- __Action_177 runs (the stock OPTIONS rows, a flash of the real options). With the rows already
  -- holding the page, the slide shows the PC page from its first frame. The stock rows' state was
  -- saved on entering PC SETTINGS (saveOpt).
  local function prefill(k)
    local page = TS3PcData and TS3PcData[k]
    if not page then return end
    local cc = ctl()
    local n = table.getn(page.rows)
    local nvis = n
    if nvis > 4 then nvis = 4 end
    for _, r in ipairs(OTHER) do cc["|ButtonOption" .. r].visibility = false end
    TS3Pc.filling = true
    for slot = 1, 4 do
      local row = "|ButtonOption" .. SLOTS[slot]
      if slot <= nvis then
        local data = page.rows[slot]
        cc[row].visibility = true
        cc[row .. "|ValueLeft"].textCRC = TEXT
        SetTextValue(row .. "|ValueLeft", data.label)
        local vl = cc[row .. "|ValueList"]
        print("ts3:pcv " .. hex(vl) .. " " .. data.choices[data.index + 1])
        setItems(vl, data, slot)
      else
        cc[row].visibility = false
      end
    end
    TS3Pc.filling = false
  end
  -- The stock OPTIONS rows back, then the focused category's page prefilled again (while the
  -- categories are shown; not while a page is open).
  local function restorePrefill()
    restoreOpt()
    if TS3Pc.on and not TS3Pc.page then
      saveOpt()
      if TS3PcData and TS3PcData[TS3Pc.cat] then prefill(TS3Pc.cat) end
    end
  end
  -- Button8 is OPTIONS (the last PC SETTINGS category: KEYBOARD AND MOUSE). The game's stock
  -- back-from-OPTIONS action always focuses |Button8|Interaction at the end of its slide; while
  -- another category is selected, intercept Button8's Focus so focus bounces straight back to the
  -- selected category on the same tick without flashing the last row.
  local function syncLastFocus()
    local cc = ctl()
    local it = cc["|Button8|Interaction"]
    if not it or not TS3PcMainSaved or not TS3PcMainSaved[8] then return end
    local n = TS3PcData and table.getn(TS3PcData) or 0
    if TS3Pc.on and TS3Pc.cat and TS3Pc.cat ~= n then
      it.Focus = "TS3PcBounceFocus()"
    else
      it.Focus = TS3PcMainSaved[8].focus
    end
  end
  function TS3PcBounceFocus()
    if TS3Pc.on and not TS3Pc.page and TS3PcData and TS3Pc.cat and
       TS3Pc.cat ~= table.getn(TS3PcData) then
      SetActiveControl(catRow(TS3Pc.cat) .. "|Interaction", GetMasterPad())
    end
  end
  function TS3PcSettings()
    if currentScene ~= Scenes.SMainMenu then return end
    TS3PcData = nil
    print("ts3:pc load")
    if TS3PcData == nil or table.getn(TS3PcData) == 0 then return end
    saveMain()
    saveOpt()
    TS3Pc.on = true
    TS3Pc.cat = 1
    TS3PcShowCats()
    if TS3PcData and TS3PcData[1] then prefill(1) end
  end
  function TS3PcShowCats()
    local cc = ctl()
    local n = table.getn(TS3PcData)
    for i = 1, 10 do
      local row = "|Button" .. i
      local k = i - (8 - n)
      if cc[row] then
        if k >= 1 and k <= n then
          cc[row].visibility = true
          cc[row .. "|BouttonText"].textCRC = TEXT
          SetTextValue(row .. "|BouttonText", TS3PcData[k].title)
          local it = cc[row .. "|Interaction"]
          it.Up = "TS3PcCatMove(-1)"
          it.Down = "TS3PcCatMove(1)"
          it.AButton = TS3PcMainSaved.optionsA
          it.BButton = "TS3PcExit()"
        else
          cc[row].visibility = false
        end
      end
    end
    syncLastFocus()
    sceneName("PC SETTINGS")
    SetActiveControl(catRow(TS3Pc.cat) .. "|Interaction", GetMasterPad())
    print("ts3:pc page 0")
  end
  function TS3PcCatMove(a, b)
    if not TS3Pc.on then return end
    local n = table.getn(TS3PcData)
    local k = TS3Pc.cat + num(a, b)
    if k < 1 then k = n end
    if k > n then k = 1 end
    TS3Pc.cat = k
    syncLastFocus()
    -- On the way back from a page the focus goes on the category once the slide is over.
    if TS3Pc.backing then return end
    SetActiveControl(catRow(k) .. "|Interaction", GetMasterPad())
    if TS3PcOptSaved then prefill(k) end
  end
  function TS3PcExit()
    print("ts3:pc hold 0")
    restoreOpt()
    restoreMain()
    TS3Pc.on = false
    print("ts3:pc off")
    SetActiveControl("|Button9|Interaction", GetMasterPad())
  end
  function TS3PcShowPage()
    TS3Pc.backing = false
    TS3Pc.gen = (TS3Pc.gen or 0) + 1
    local cc = ctl()
    local page = TS3PcData[TS3Pc.cat]
    TS3Pc.page = page
    TS3Pc.top = 0
    TS3Pc.f = 1
    local n = table.getn(page.rows)
    TS3Pc.nvis = n
    if n > 4 then TS3Pc.nvis = 4 end
    for _, r in ipairs(OTHER) do cc["|ButtonOption" .. r].visibility = false end
    for k = 1, 4 do
      local row = "|ButtonOption" .. SLOTS[k]
      if k <= TS3Pc.nvis then
        cc[row].visibility = true
        local vl = cc[row .. "|ValueList"]
        vl.SelChange = TS3PcOptSaved[2].selchange
        vl.Up = "TS3PcMove(-1)"
        vl.Down = "TS3PcMove(1)"
        vl.BButton = "TS3PcBack()"
        vl.XButton = "TS3PcApplyAsk()"
        vl.YButton = "TS3PcDefaultsAsk()"
      else
        cc[row].visibility = false
      end
    end
    -- A change is held until Apply (X); leaving with changes asks (TS3PcBack).
    print("ts3:pc hold 1")
    print("ts3:pc load")
    if TS3PcData and TS3PcData[TS3Pc.cat] then
      page = TS3PcData[TS3Pc.cat]
      TS3Pc.page = page
    end
    fill()
    SetActiveControl("|ButtonOption" .. SLOTS[1] .. "|ValueList", GetMasterPad())
    hint()
    help()
    print("ts3:pc page " .. TS3Pc.cat .. " (" .. TS3Pc.gen .. ")")
  end
  -- B on a PC page: the stock back action of the row (run by the game for that control: the slide
  -- back to the main rows), then the categories' focus and name once the slide is over (the game
  -- focuses OPTIONS' row and names the bar last). Back from a value row runs none of the Lua steps of
  -- back from the OPTIONS rows (__Action_110 ...: run pcs6a).
  -- B on a page: with changes not applied, the game's message box asks "Apply these settings?"
  -- first (TS3PcAsk); No puts the old settings back.
  function TS3PcBack()
    if not TS3Pc.on or not TS3Pc.page or TS3PcAsking or TS3Pc.answering then return end
    print("ts3:pc pending")
    if TS3PcPending then return TS3PcAsk("leave") end
    return TS3PcBackNow()
  end
  -- Finish returning from a PC Settings page to the category list (called immediately from the
  -- value-list back-action's end-of-slide SceneName step, or from the fallback timer if needed).
  local function finishBack()
    if not TS3Pc.on or not TS3Pc.backing or TS3Pc.page then return end
    TS3Pc.backing = false
    TS3Pc.gen = (TS3Pc.gen or 0) + 1
    restorePrefill()
    if not TS3Pc.on then return end
    syncLastFocus()
    sceneName("PC SETTINGS")
    SetActiveControl(catRow(TS3Pc.cat) .. "|Interaction", GetMasterPad())
    -- An A pressed during the slide is held by the game and lands on the row focused here: its page
    -- opens inside this call and the focus set here wins over the page's (run pcs16a: B then left
    -- PC SETTINGS from the PERFORMANCE page). The page's row gets it back.
    if TS3Pc.page then
      print("ts3:pc note a page opened as the categories came back")
      SetActiveControl("|ButtonOption" .. SLOTS[TS3Pc.f] .. "|ValueList", GetMasterPad())
      return
    end
    print("ts3:pc page 0")
  end
  function TS3PcBackNow()
    if not TS3Pc.on or not TS3Pc.page then return end
    print("ts3:pc hold 0")
    local row = "|ButtonOption" .. SLOTS[TS3Pc.f] .. "|ValueList"
    local b = TS3PcOptSaved[SLOTS[TS3Pc.f]].b
    TS3Pc.page = nil
    TS3Pc.backing = true
    TS3Pc.gen = (TS3Pc.gen or 0) + 1
    local gen, pc = TS3Pc.gen, TS3Pc
    syncLastFocus()
    print("ts3:pc note back from page " .. TS3Pc.cat .. " (" .. gen .. ")")
    print("ts3:pcv clear")
    -- Safety fallback in case a back-action's SceneName step does not fire; normally finishBack()
    -- runs immediately on the exact slide-end frame and bumps TS3Pc.gen so this is a no-op.
    TS3PcLater = function()
      if TS3Pc ~= pc or TS3Pc.gen ~= gen or TS3Pc.page then
        print("ts3:pc note later step skipped")
        return
      end
      finishBack()
    end
    print("ts3:pc later 900")
    SetControlAction(row, b)
  end
  function TS3PcMove(a, b)
    -- During the slide back the page's row still has the focus: Up/Down move the category.
    if TS3Pc.on and TS3Pc.backing then return TS3PcCatMove(a, b) end
    if not TS3Pc.on or not TS3Pc.page then return end
    local n = table.getn(TS3Pc.page.rows)
    local f = TS3Pc.f + num(a, b)
    local top = TS3Pc.top
    if f < 1 then
      if top > 0 then top = top - 1 f = 1 else top = n - TS3Pc.nvis f = TS3Pc.nvis end
    elseif f > TS3Pc.nvis then
      if top + TS3Pc.nvis < n then top = top + 1 f = TS3Pc.nvis else top = 0 f = 1 end
    end
    TS3Pc.f = f
    if top ~= TS3Pc.top then
      TS3Pc.top = top
      fill()
    end
    SetActiveControl("|ButtonOption" .. SLOTS[f] .. "|ValueList", GetMasterPad())
    hint()
  end
  -- A value list changed: the row whose list no longer shows the setting's choice.
  function TS3PcSel(a, b)
    if not TS3Pc.on or TS3Pc.filling or not TS3Pc.page then return end
    local cc = ctl()
    for k = 1, TS3Pc.nvis do
      local data = TS3Pc.page.rows[TS3Pc.top + k]
      local vl = cc["|ButtonOption" .. SLOTS[k] .. "|ValueList"]
      local sel = vl.curSel
      if sel ~= nil and sel ~= data.index then
        print("ts3:pc choose " .. data.key .. " " .. sel)
        TS3PcReload(k)
        return
      end
    end
  end
  -- The settings as they are now (a choice can change another row's choices: monitor, refresh rate).
  -- `changed`: the slot the player changed; its items are built again (the new item may have been
  -- drawn before the change reached the port: run pcs4a, SHARPENING kept showing 4).
  function TS3PcReload(changed)
    print("ts3:pc load")
    if TS3PcData == nil or TS3PcData[TS3Pc.cat] == nil then return end
    local cc = ctl()
    TS3Pc.page = TS3PcData[TS3Pc.cat]
    TS3Pc.filling = true
    for k = 1, TS3Pc.nvis do
      local data = TS3Pc.page.rows[TS3Pc.top + k]
      local vl = cc["|ButtonOption" .. SLOTS[k] .. "|ValueList"]
      if data then
        print("ts3:pcv " .. hex(vl) .. " " .. data.choices[data.index + 1])
        if k == changed or TS3Pc.shown[k] ~= table.concat(data.choices, "|") then
          setItems(vl, data, k)
        elseif vl.curSel ~= data.index then
          vl.curSel = data.index
          vl.dirty = true
        end
      end
    end
    TS3Pc.filling = false
    hint()
    help()
  end
  -- The questions, in the game's own message box (as EXIT GAME's: database -788260004, PushLayer
  -- "SMessageBox"), type 923135837 (two buttons, as the game's yes / no questions); the host draws
  -- the port's question over the stock text (its |Message node: ts3:pcv), set by the box's own
  -- step that names it (SMessageBox.__Action_26).
  local QUESTIONS = {apply = "APPLY THESE SETTINGS?", leave = "APPLY THESE SETTINGS?",
                     defaults = "RESTORE THE DEFAULT PC SETTINGS?"}
  local DB = -788260004
  local function boxText()
    local mb = Scenes.SMessageBox
    if mb == nil or mb.Controls == nil then return end
    local m = mb.Controls["|Message"]
    if m and TS3PcAsking then
      TS3Pc.boxNode = hex(m)
      print("ts3:pcv " .. TS3Pc.boxNode .. " " .. QUESTIONS[TS3PcAsking])
    end
  end
  local function wrapBox()
    local mb = Scenes.SMessageBox
    if mb == nil or TS3PcBoxWrapped == mb then return end
    TS3PcBoxWrapped = mb
    local named = mb.__Action_26
    mb.__Action_26 = function(self, a, b)
      local r = named(self, a, b)
      boxText()
      return r
    end
  end
  function TS3PcAsk(kind)
    if not TS3Pc.on or not TS3Pc.page or TS3PcAsking or TS3Pc.answering then return end
    TS3PcAsking = kind
    ExecuteAttributeRequest(DB, 1, 1341862823):SetValueCKey(923135837)
    ExecuteAttributeRequest(DB, 1, -1931541975):SetValueCKey(-952752284)
    ExecuteAttributeRequest(DB, 1, 569766696):SetValueCKey(-247547348)
    ExecuteAttributeRequest(DB, 1, -122764471):SetValueCKey(1224334358)
    -- The box opens once the press is over: the press that asks would reach the box too (run pa1:
    -- Y, B and the keyboard's keys closed it at once, answering NO).
    local pc = TS3Pc
    TS3PcLater = function()
      if TS3Pc ~= pc or not TS3Pc.on or not TS3Pc.page then TS3PcAsking = nil return end
      wrapBox()
      print("ts3:pc note ask " .. kind)
      PushLayer("SMessageBox")
      wrapBox()
      boxText()
    end
    print("ts3:pc later 250")
  end
  function TS3PcApplyAsk()
    if not TS3Pc.on or not TS3Pc.page or TS3PcAsking or TS3Pc.answering then return end
    print("ts3:pc pending")
    if not TS3PcPending then print("ts3:pc note nothing to apply") return end
    TS3PcAsk("apply")
  end
  function TS3PcDefaultsAsk() TS3PcAsk("defaults") end
  -- The box closed (the scene's MessageBox_Closed, MenuActivateLua): the answer is acted on a moment
  -- later, once the box is gone and the page has its focus back.
  function TS3PcAnswered()
    local kind = TS3PcAsking
    TS3PcAsking = nil
    local answer = ExecuteAttributeRequest(DB, 1, -1967890647):GetValueCKey()
    -- YES / NO box (runs pa1, pa2): YES 1303016265, NO (focused first) -231863107, B 1371193412.
    local yes = answer == 1303016265
    if TS3Pc.boxNode then print("ts3:pcv del " .. TS3Pc.boxNode) TS3Pc.boxNode = nil end
    print("ts3:pc note answer " .. kind .. " " .. tostring(answer) .. (yes and " (yes)" or " (no)"))
    local pc = TS3Pc
    pc.answering = true
    TS3PcLater = function()
      pc.answering = false
      if TS3Pc ~= pc or not TS3Pc.on or not TS3Pc.page then return end
      if kind == "leave" then
        if yes then print("ts3:pc apply") else print("ts3:pc revert") end
        return TS3PcBackNow()
      end
      if yes then print(kind == "apply" and "ts3:pc apply" or "ts3:pc defaults") end
      TS3PcReload(0)
      SetActiveControl("|ButtonOption" .. SLOTS[TS3Pc.f] .. "|ValueList", GetMasterPad())
    end
    print("ts3:pc later 300")
  end
  TS3PcHooks = {restoreOpt = restoreOpt, restorePrefill = restorePrefill, sceneName = sceneName,
                catRow = catRow, finishBack = finishBack}
end
local s = Scenes.SMainMenu
if TS3PcWrapped ~= s then
  TS3PcWrapped = s
  -- SPEED UNITS' SelChange step (every list's on a PC page): the port's while a page is open or its
  -- rows are being filled or put back.
  local speed = s.__Action_54
  s.__Action_54 = function(self, a, b)
    if TS3Pc.filling then return end
    if TS3Pc.on and TS3Pc.page then return TS3PcSel() end
    if TS3PcOptSaved then return end
    return speed(self, a, b)
  end

  -- OPTIONS' open action, last step (sets the bottom bar's name): a category opened from PC SETTINGS.
  local opened = s.__Action_177
  s.__Action_177 = function(self, a, b)
    local r = opened(self, a, b)
    if TS3Pc.on and TS3Pc.cat then
      TS3PcShowPage()
    end
    return r
  end
  -- Back from OPTIONS (Interaction rows: __Action_110) and from the four ValueList rows
  -- (ButtonOption2/4/5/6: __Action_56, __Action_68, __Action_112, __Action_159), last step (sets
  -- the bottom bar's SceneName). Finishing back immediately on the slide-end frame eliminates the
  -- 900 ms jump to Button8 (KEYBOARD AND MOUSE) and MAIN MENU flash.
  for _, name in ipairs({"__Action_56", "__Action_68", "__Action_110", "__Action_112", "__Action_159"}) do
    local orig = s[name]
    if orig then
      s[name] = function(self, a, b)
        local r = orig(self, a, b)
        if TS3Pc.on and TS3Pc.backing then
          TS3PcHooks.finishBack()
        else
          TS3PcHooks.restorePrefill()
        end
        return r
      end
    end
  end
end
)LUA";

// Replaces the string constant that follows the constant `key` in a Lua 5.0 chunk (big-endian,
// 4-byte size_t: type 4, size with the NUL, bytes) with `value`. False if it isn't there.
bool ReplaceStringAfter(std::vector<uint8_t>& chunk, const std::string& key,
                        const std::function<std::vector<uint8_t>(const std::vector<uint8_t>&)>& f) {
  std::vector<uint8_t> pattern = {4};
  PutBe32(pattern, uint32_t(key.size() + 1));
  pattern.insert(pattern.end(), key.begin(), key.end());
  pattern.push_back(0);
  auto it = std::search(chunk.begin(), chunk.end(), pattern.begin(), pattern.end());
  if (it == chunk.end()) {
    return false;
  }
  const size_t at = size_t(it - chunk.begin()) + pattern.size();
  if (at + 5 > chunk.size() || chunk[at] != 4) {
    return false;
  }
  const uint32_t size = Be32(&chunk[at + 1]);
  if (size == 0 || at + 5 + size > chunk.size()) {
    return false;
  }
  const std::vector<uint8_t> old(chunk.begin() + at + 5, chunk.begin() + at + 5 + size - 1);
  std::vector<uint8_t> value = f(old);
  if (value.empty()) {
    return false;
  }
  std::vector<uint8_t> repl;
  PutBe32(repl, uint32_t(value.size() + 1));
  repl.insert(repl.end(), value.begin(), value.end());
  repl.push_back(0);
  chunk.erase(chunk.begin() + at + 1, chunk.begin() + at + 5 + size);
  chunk.insert(chunk.begin() + at + 1, repl.begin(), repl.end());
  return true;
}

}  // namespace

REX_HOOK_RAW(sub_82731998) {
  const uint32_t L = ctx.r3.u32;
  const std::string name = GuestString(base, ctx.r6.u32);
  {
    std::lock_guard lock(g_mutex);
    const bool fresh = g_states.insert(L).second;
    if (name.size() > 6 && name.compare(name.size() - 6, 6, ".scene") == 0) {
      g_ui_state = L;  // a scene's script (its layout, .sceneData, loads into a state of its own)
    }
    if (REXCVAR_GET(ts3_lua_trace)) {
      static int logged = 0;
      if (fresh || logged < 200) {
        ++logged;
        REXLOG_INFO("ts3 lua: load into state {:08X}{}: {}", L, fresh ? " (new)" : "", name);
      }
    }
  }
  // Port Lua to run in the chunk's state right after the chunk itself ran.
  std::string post;
  const uint32_t reader_data = ctx.r5.u32;  // {chunk address, size} for the game's reader
  const uint32_t chunk_address = REX_LOAD_U32(reader_data), chunk_size = REX_LOAD_U32(reader_data + 4);
  uint32_t patched_chunk = 0;
  const bool rows = REXCVAR_GET(ts3_pc_menu_rows);
  const MenuPatch* layout_patch = rows ? PatchForChunk(name, ".sceneData") : nullptr;
  const MenuPatch* scene_patch = rows ? PatchForChunk(name, ".scene") : nullptr;
  if (layout_patch && chunk_size < 0x100000) {
    std::vector<uint8_t> chunk(base + chunk_address, base + chunk_address + chunk_size);
    std::vector<std::pair<std::string, uint32_t>> added;
    if (ReplaceStringAfter(chunk, "ControlData", [&](const std::vector<uint8_t>& blob) {
          return AddMenuControls(blob, *layout_patch, added);
        })) {
      std::lock_guard lock(g_mutex);
      g_new_controls[layout_patch - kMenuPatches] = added;
      patched_chunk = rex::system::kernel_memory()->SystemHeapAlloc(uint32_t(chunk.size()));
    }
    if (patched_chunk) {
      std::memcpy(base + patched_chunk, chunk.data(), chunk.size());
      REX_STORE_U32(reader_data, patched_chunk);
      REX_STORE_U32(reader_data + 4, uint32_t(chunk.size()));
      post = MenuLayoutLua(*layout_patch);
      if (std::string(layout_patch->scene) == "SMainMenu") {
        g_mainmenu_layout_patched = true;
      } else if (std::string(layout_patch->scene) == "SInGame") {
        g_pause_layout_patched = true;
      }
    } else {
      REXLOG_WARN("ts3 menu: {} is not the layout expected; the PC rows are left out", name);
    }
  } else if (scene_patch) {
    std::lock_guard lock(g_mutex);
    const auto& added = g_new_controls[scene_patch - kMenuPatches];
    if (added.empty()) {
      REXLOG_WARN("ts3 menu: {} came before its layout; the PC rows are left out", name);
    } else {
      post = MenuSceneLua(*scene_patch, added);
    }
  } else {
    const std::string layout = REXCVAR_GET(ts3_lua_layout);
    if (const size_t colon = layout.find(':');
        colon != std::string::npos && layout.substr(0, colon) == name) {
      post = ReadSource(layout.substr(colon + 1));
    }
  }
  __imp__sub_82731998(ctx, base);
  if (patched_chunk) {  // the loaded function has its own copy of everything
    REX_STORE_U32(reader_data, chunk_address);
    REX_STORE_U32(reader_data + 4, chunk_size);
    rex::system::kernel_memory()->SystemHeapFree(patched_chunk);
  }
  if (post.empty() || ctx.r3.u32 != 0) {
    return;
  }
  // Run the chunk here, then the port's Lua on what it built, and give the game a chunk that does
  // nothing to run in its place.
  const uint32_t run = CallTop(ctx, base, L);
  const uint32_t port = run == 0 ? RunLua(ctx, base, L, post + "\nreturn function() end") : 99;
  if (port != 0) {
    RunLua(ctx, base, L, "return function() end");
  }
  REXLOG_INFO("ts3 lua: {} patched: chunk {} port {}", name, run, port);
  ctx.r3.u64 = 0;
}

// sub_82717490: Lua's print, a stub in the release game (returns 0). With ts3_lua_trace it logs its
// strings and numbers. L+16 is the stack base, L+12 the top; a value is 16 bytes, its type at +0
// (1 boolean, 3 number, 4 string); sub_8272CA80 is luaL_checklstring(L, n, len).
extern std::mutex g_watch_mutex;
extern std::set<uint32_t> g_watch;

REX_HOOK_RAW(sub_82717490) {
  const uint32_t L = ctx.r3.u32;
  {
    // print("ts3:...") from the port's own Lua: a host action.
    const uint32_t first = REX_LOAD_U32(L + 16);
    if (REX_LOAD_U32(L + 12) > first && int32_t(REX_LOAD_U32(first)) == 4) {
      const auto r1 = ctx.r1;
      ctx.r3.u64 = L;
      ctx.r4.u64 = 1;
      ctx.r5.u64 = 0;
      sub_8272CA80(ctx, base);
      ctx.r1 = r1;
      const std::string text = GuestString(base, ctx.r3.u32, 200);
      ctx.r3.u64 = L;
      if (text.rfind("ts3:watch ", 0) == 0 && REXCVAR_GET(ts3_lua_trace)) {
        uint32_t node = 0;
        if (std::sscanf(text.c_str() + 10, "%x", &node) == 1) {
          std::lock_guard lock(g_watch_mutex);
          g_watch.insert(node);
        }
        ctx.r3.u64 = 0;
        return;
      }
      if (text.rfind("ts3:tree ", 0) == 0 && REXCVAR_GET(ts3_lua_trace)) {
        // Research: "ts3:tree <label> <hex node>": the node and everything under it (first child at
        // +0x14, next sibling at +0x18), 0xA0 bytes each, with the depth.
        char label[64] = {};
        uint32_t address = 0;
        if (std::sscanf(text.c_str() + 9, "%63s %x", label, &address) == 2) {
          int count = 0;
          std::function<void(uint32_t, int)> walk = [&](uint32_t node, int depth) {
            for (; node >= 0x40000000 && node < 0xE0000000 && count < 64; ++count) {
              std::string line;
              for (uint32_t w = 0; w < 0xA0; w += 4) {
                line += fmt::format(" {:08X}", REX_LOAD_U32(node + w));
              }
              REXLOG_INFO("ts3 tree {} {} {:08X}:{}", label, depth, node, line);
              walk(REX_LOAD_U32(node + 0x14), depth + 1);
              node = REX_LOAD_U32(node + 0x18);
            }
          };
          walk(address, 0);
        }
        ctx.r3.u64 = 0;
        return;
      }
      if (text.rfind("ts3:dump ", 0) == 0 && REXCVAR_GET(ts3_lua_trace)) {
        // Research: "ts3:dump <label> <hex address>": 0x200 bytes there, then 0x200 bytes at the
        // guest pointers at +0x10 and +0x14.
        char label[64] = {};
        uint32_t address = 0;
        if (std::sscanf(text.c_str() + 9, "%63s %x", label, &address) == 2) {
          auto dump = [&](const char* what, uint32_t at, uint32_t size) {
            if (at < 0x40000000 || at >= 0xE0000000) {
              return;
            }
            for (uint32_t off = 0; off < size; off += 32) {
              std::string line;
              for (uint32_t w = 0; w < 32; w += 4) {
                line += fmt::format(" {:08X}", REX_LOAD_U32(at + off + w));
              }
              REXLOG_INFO("ts3 dump {} {} +{:03X}:{}", label, what, off, line);
            }
          };
          dump("obj", address, 0x200);
          for (uint32_t i = 0; i < 2; ++i) {  // the words at +0x10 and +0x14
            const uint32_t p = REX_LOAD_U32(address + 0x10 + i * 4);
            dump(i == 0 ? "p10" : "p14", p, 0x200);
          }
        }
        ctx.r3.u64 = 0;
        return;
      }
      if (text.rfind("ts3:pause ", 0) == 0) {
        ts3::OnPauseLua(text.c_str() + 10);
        ctx.r3.u64 = 0;
        return;
      }
      if (text.rfind("ts3:pc", 0) == 0) {
        if (text == "ts3:pc load") {
          // The pages' data, into the calling state now (the Lua waits for it).
          const uint32_t status = RunLua(ctx, base, L, PcDataLua());
          if (status != 0) {
            REXLOG_WARN("ts3 pc: the pages' data failed ({})", status);
          }
        } else if (text.rfind("ts3:pc choose ", 0) == 0) {
          const std::string rest = text.substr(14);
          const size_t space = rest.rfind(' ');
          if (space != std::string::npos) {
            ts3::PcChoose(rest.substr(0, space), std::atoi(rest.c_str() + space + 1));
          }
        } else if (text == "ts3:pcv clear" || text == "ts3:pc off") {
          std::lock_guard lock(g_pc_mutex);
          g_pc_values.clear();
          g_pc_values_any = false;
          if (text == "ts3:pc off") {
            REXLOG_INFO("ts3 pc: closed");
          }
        } else if (text.rfind("ts3:pcv del ", 0) == 0) {
          const uint32_t node = uint32_t(std::strtoul(text.c_str() + 12, nullptr, 16));
          std::lock_guard lock(g_pc_mutex);
          g_pc_values.erase(node);
          g_pc_values_any = !g_pc_values.empty();
        } else if (text.rfind("ts3:pcv ", 0) == 0) {
          const std::string rest = text.substr(8);
          const size_t space = rest.find(' ');
          if (space != std::string::npos) {
            const uint32_t node = uint32_t(std::strtoul(rest.substr(0, space).c_str(), nullptr, 16));
            std::lock_guard lock(g_pc_mutex);
            if (g_pc_values[node] != rest.substr(space + 1)) {
              REXLOG_INFO("ts3 pc: value {:08X} '{}'", node, rest.substr(space + 1));
            }
            g_pc_values[node] = rest.substr(space + 1);
            g_pc_values_any = true;
          }
        } else if (text.rfind("ts3:pc later ", 0) == 0) {
          // Run TS3PcLater in this state after that many milliseconds (from the text draw, which runs
          // on this guest thread between the UI's Lua steps).
          std::lock_guard lock(g_pc_mutex);
          g_pc_later_state = L;
          g_pc_later_at = std::chrono::steady_clock::now() +
                          std::chrono::milliseconds(std::atoi(text.c_str() + 13));
          g_pc_later_any = true;
        } else if (text == "ts3:pc hold 1" || text == "ts3:pc hold 0") {
          ts3::PcHold(text.back() == '1');
        } else if (text == "ts3:pc pending") {
          // Into the calling state now, as the pages' data (the Lua reads it next).
          const bool pending = ts3::PcHasPending();
          RunLua(ctx, base, L, pending ? "TS3PcPending = true" : "TS3PcPending = false");
          REXLOG_INFO("ts3 pc: pending changes: {}", pending ? "yes" : "no");
        } else if (text == "ts3:pc apply") {
          ts3::PcApply();
        } else if (text == "ts3:pc revert") {
          ts3::PcRevert();
        } else if (text == "ts3:pc defaults") {
          ts3::PcRestoreDefaults();
        } else if (text.rfind("ts3:pc note ", 0) == 0) {
          REXLOG_INFO("ts3 pc: {}", text.substr(12));
        } else if (text.rfind("ts3:pc page ", 0) == 0) {
          REXLOG_INFO("ts3 pc: page {}", text.substr(12));
        }
        ctx.r3.u64 = 0;
        return;
      }
      if (text.rfind("ts3:", 0) == 0) {
        std::function<void()> action;
        {
          std::lock_guard lock(g_mutex);
          if (text == "ts3:quit") {
            action = g_actions.quit_game;
          }
        }
        REXLOG_INFO("ts3 menu: {}{}", text, action ? "" : " (no host action)");
        if (action) {
          action();
        }
        ctx.r3.u64 = 0;
        return;
      }
    }
  }
  if (!REXCVAR_GET(ts3_lua_trace)) {
    __imp__sub_82717490(ctx, base);
    return;
  }
  const uint32_t stack = REX_LOAD_U32(L + 16), top = REX_LOAD_U32(L + 12);
  const uint32_t n = top > stack ? (top - stack) / 16 : 0;
  std::string line;
  for (uint32_t i = 1; i <= n && i <= 32; ++i) {
    const uint32_t value = stack + (i - 1) * 16;
    const int32_t type = int32_t(REX_LOAD_U32(value));
    if (i > 1) {
      line += '\t';
    }
    if (type == 3 || type == 4) {
      ctx.r3.u64 = L;
      ctx.r4.u64 = i;
      ctx.r5.u64 = 0;
      sub_8272CA80(ctx, base);
      line += GuestString(base, ctx.r3.u32, 4000);
    } else if (type == 1) {
      line += REX_LOAD_U32(value + 8) ? "true" : "false";
    } else if (type == 0) {
      line += "nil";
    } else {
      line += fmt::format("<type {} {:08X}>", type, REX_LOAD_U32(value + 8));
    }
  }
  REXLOG_INFO("ts3 lua print: {}", line);
  ctx.r3.u64 = 0;
}

// The scenes shown (activated and not deactivated since), for the wide picture's HUD placement.
std::mutex g_scenes_mutex;
std::set<std::string> g_scenes_shown;
void NoteSceneShown(const std::string& name, bool shown) {
  std::set<std::string> now;
  {
    std::lock_guard lock(g_scenes_mutex);
    const bool changed = shown ? g_scenes_shown.insert(name).second : g_scenes_shown.erase(name) > 0;
    if (!changed) {
      return;
    }
    now = g_scenes_shown;
  }
  ts3::SetUiScenes(now);
}

REX_HOOK_RAW(sub_822DF018) {
  const uint32_t scene = ctx.r3.u32;
  __imp__sub_822DF018(ctx, base);
  if (REX_LOAD_U8(scene + 118)) {
    NoteSceneShown(GuestString(base, REX_LOAD_U32(scene + 96), 64), false);
    ts3::OnPauseSceneDeactivated(scene);
  }
}

REX_HOOK_RAW(sub_822DEF58) {
  const uint32_t scene = ctx.r3.u32;
  const bool coming_up = REX_LOAD_U8(scene + 118) != 0;
  __imp__sub_822DEF58(ctx, base);
  const std::string name = GuestString(base, REX_LOAD_U32(scene + 96), 64);
  if (!REX_LOAD_U8(scene + 118)) {
    if (!ts3::ReplacesPauseScene(name.c_str())) {  // not drawn: the HUD stays where it is in play
      NoteSceneShown(name, true);
    }
    if (coming_up) {
      ts3::OnPauseSceneActivated(base, scene, name.c_str());
    }
  }
  if (REXCVAR_GET(ts3_lua_trace)) {
    REXLOG_INFO("ts3 lua: scene activated: {} (UI state {:08X})", name, g_ui_state);
  }
  if (REXCVAR_GET(ts3_pc_menu_rows) && g_ui_state) {
    for (const auto& patch : kMenuPatches) {
      if (name == patch.scene && PatchEnabled(patch)) {
        std::string code = MenuActivateLua(patch);
        if (std::string(patch.scene) == "SMainMenu") {
          code += kPcSettingsLua;
        }
        const uint32_t status = RunLua(ctx, base, g_ui_state, code);
        if (status != 0) {
          REXLOG_WARN("ts3 menu: the PC rows' actions in {} failed ({})", name, status);
        }
      }
    }
  }
  const std::string test = REXCVAR_GET(ts3_lua_test);
  if (const size_t colon = test.find(':'); colon != std::string::npos && g_ui_state &&
                                           test.substr(0, colon) == name) {
    std::string code = test.substr(colon + 1);
    if (!code.empty() && code[0] == '@') {  // @path: the source is in that file
      std::FILE* file = std::fopen(code.c_str() + 1, "rb");
      code.clear();
      if (file) {
        char buffer[4096];
        for (size_t n; (n = std::fread(buffer, 1, sizeof(buffer), file)) > 0;) {
          code.append(buffer, n);
        }
        std::fclose(file);
      }
    }
    const uint32_t status = RunLua(ctx, base, g_ui_state, code);
    REXLOG_INFO("ts3 lua: test in {} returned {}: {}", name, status, test.substr(colon + 1, 80));
  }
}

// sub_82313BD8: RGuiTemplateNode's load from a SceneData node table (reads TemplateName and
// ChangedAttributes, then makes the instance). With ts3_lua_trace: one line per template node, to
// see which of a scene's template nodes the game builds.
REX_HOOK_RAW(sub_82313BD8) {
  const uint32_t node = ctx.r3.u32;
  __imp__sub_82313BD8(ctx, base);
  if (REXCVAR_GET(ts3_lua_trace)) {
    static int logged = 0;
    if (logged++ < 400) {
      REXLOG_INFO("ts3 lua: template node {:08X} loaded, returned {:08X}", node, ctx.r3.u32);
    }
  }
}

// Research (ts3_lua_trace). The UI's render objects (text, pictures) are baked per scene into a
// pack, one object per node of each template instance, named CRC("Crc%X" of
// CRC("<template>_<n>_<node>")). The text manager's make call (sub_82816290 -> sub_82815068) asks
// sub_82814E10 for the next unused key and looks it up in the pack; a template copy the pack wasn't
// baked with gets nothing. This logs each key (NOTES 22).
//
// The main menu's PC rows add two TButton copies to the 20 the pack was baked with, so the last two
// copies made (OPTIONS > ACHIEVEMENTS and CREDITS) found no text and showed empty (NOTES 28 / 30).
// Fix: give each copy a baked object of its own. The two new rows (made 2nd and 3rd, right after
// OPTIONS) take the objects of ButtonOnline9 / 10 (Xbox LIVE's sub-rows, never shown on PC: the game
// stops at the sign-in question, NOTES 14), those two take the spare keys 20 / 21, every other copy its
// stock number. Switch: ts3_pc_rows_keys.
REXCVAR_DEFINE_BOOL(ts3_pc_rows_keys, true, "Top Spin 3",
                    "Main menu PC rows: give every TButton copy its own baked text (fixes the empty "
                    "ACHIEVEMENTS / CREDITS rows); off = the copies take the next keys as made");

int MainMenuButtonKey(int made) {
  // made: the copy's place in the patched scene (0 OPTIONS, 1 PC SETTINGS, 2 EXIT GAME, 3.. the stock
  // rows after OPTIONS, two places later than in the stock scene). Stock places: Button8..Button1 0-7,
  // ButtonSingle1-4 8-11, ButtonOnline1, 2, 8, 9, 10 12-16, ButtonOption1, 7, 8 17-19.
  if (made == 1) return 15;
  if (made == 2) return 16;
  if (made == 15 + 2) return 20;
  if (made == 16 + 2) return 21;
  return made >= 3 ? made - 2 : made;
}

// Research for the pause rows (NOTES 22 / 30): SInGame's pack has 4 TIGSettingButton copies, all
// shown, so there is none to give the two new rows. ts3_pause_rows_share gives them copies 0 and 1's
// objects (shared with RESUME and the next row) to see whether a row with objects draws at all.
REXCVAR_DEFINE_BOOL(ts3_pause_rows_share, false, "Top Spin 3/Debug",
                    "Research: the pause menu's new rows use stock copies 0 / 1's baked text");
REXCVAR_DEFINE_BOOL(ts3_pause_rows_borrow, false, "Top Spin 3/Debug",
                    "Experimental: the pause menu's new rows' labels borrow the pack objects of the "
                    "arrows RESUME MATCH / EXIT MATCH never show (NOTES 22)");
REXCVAR_DEFINE_BOOL(ts3_pause_rows_table, false, "Top Spin 3/Debug",
                    "Research (with ts3_pause_rows_own): the copies are added to the pack's entry table (a "
                    "longer table in heap memory), to see whether the draw walks that table (NOTES 22)");
REXCVAR_DEFINE_BOOL(ts3_pause_rows_swap, false, "Top Spin 3/Debug",
                    "Research (with ts3_pause_rows_own): the stock rows get the copies and the new rows the "
                    "pack's own objects, to see whether a pack object's address is what draws");
REXCVAR_DEFINE_BOOL(ts3_pause_rows_own, false, "Top Spin 3/Debug",
                    "Experimental: the pause menu's new rows' baked objects come from the pack hook");

REX_HOOK_RAW(sub_82814E10) {
  const uint32_t inner = ctx.r3.u32, out = ctx.r6.u32;
  __imp__sub_82814E10(ctx, base);
  if (ctx.r3.u32 && REXCVAR_GET(ts3_pc_rows_keys) && REXCVAR_GET(ts3_pc_menu_rows)) {
    const uint32_t pack = REX_LOAD_U32(inner + 0x488);
    std::string key = GuestString(base, out, 96);
    if (key.rfind("TIGSettingButton_", 0) == 0 &&
        (REXCVAR_GET(ts3_pause_rows_share) || REXCVAR_GET(ts3_pause_rows_own))) {
      if (key.rfind("TIGSettingButton_0_", 0) == 0 && g_pause_layout_patched.exchange(false)) {
        g_pause_pack = pack;
      }
      const size_t under = key.find('_', 17);
      if (pack == g_pause_pack.load() && under != std::string::npos && REXCVAR_GET(ts3_pause_rows_share)) {
        const int n = std::atoi(key.c_str() + 17);
        const int per_copy = key.compare(under, std::string::npos, "_BouttonText") == 0 ? 2 : 1;
        if (n >= 4 * per_copy) {
          key = fmt::format("TIGSettingButton_{}{}", n - 4 * per_copy, key.substr(under));
          for (size_t i = 0; i <= key.size(); ++i) {
            REX_STORE_U8(out + uint32_t(i), i < key.size() ? uint8_t(key[i]) : 0);
          }
        }
      }
    } else if (key.rfind("TButton_", 0) == 0) {
      if (key.rfind("TButton_0_", 0) == 0 && g_mainmenu_layout_patched.exchange(false)) {
        g_mainmenu_pack = pack;  // the first TButton key after the main menu's layout was patched
      }
      const size_t under = key.find('_', 8);
      if (pack == g_mainmenu_pack.load() && under != std::string::npos) {
        const int made = std::atoi(key.c_str() + 8);
        const int want = MainMenuButtonKey(made);
        if (want != made) {
          key = fmt::format("TButton_{}{}", want, key.substr(under));
          for (size_t i = 0; i <= key.size(); ++i) {
            REX_STORE_U8(out + uint32_t(i), i < key.size() ? uint8_t(key[i]) : 0);
          }
        }
      }
    }
  }
  if (REXCVAR_GET(ts3_lua_trace)) {
    static int logged = 0;
    if (logged++ < 20000) {
      REXLOG_INFO("ts3 text: key '{}' -> {} pack {:08X}",
                  ctx.r3.u32 ? GuestString(base, out, 96) : std::string(), ctx.r3.u32,
                  REX_LOAD_U32(inner + 0x488));
    }
  }
}

// sub_82811E28(manager, key): the pack's baked object for CRC(key), or 0. The pack (manager + 0x488)
// starts with the entry table's offset and count; an entry is {offset from the entry to its object,
// type}. With ts3_pause_rows_own, a pause-row key the pack has no object for (the two new rows'
// copies 4 / 5) gets a copy of the same node's object of stock copy 0 / 1, made once per key: the new
// rows' texts then have objects of their own instead of driving the stock rows' (NOTES 22).
std::mutex g_clone_mutex;
std::map<std::string, uint32_t> g_clones;
// Copies 0 / 1's objects as the pack has them, taken at their first lookup (before the caller
// claims them: a copy taken later carries the stock row's claim and draws nothing, `pown1`).
std::map<std::string, std::vector<uint8_t>> g_pristine;
std::map<std::string, uint32_t> g_stock_object;  // ts3_pause_rows_swap: copies 0 / 1's pack objects
uint32_t g_clones_pack = 0;
uint32_t g_pack_end = 0;    // the pack's end before any entry was added (ts3_pause_rows_table)
uint32_t g_new_table = 0, g_new_capacity = 0;

// ts3_pause_rows_table: add `object` to the pack's entry table as an entry of `type`. The first time,
// the table moves to heap memory with room for more (entries are offsets from themselves).
void AddPackEntry(uint8_t* base, uint32_t pack, uint32_t object, uint32_t type) {
  const uint32_t table = pack + REX_LOAD_U32(pack);
  const uint32_t count = REX_LOAD_U32(pack + 4);
  if (table != g_new_table) {
    const uint32_t capacity = count + 64;
    const uint32_t fresh = rex::system::kernel_memory()->SystemHeapAlloc(capacity * 8, 0x80);
    if (!fresh) {
      return;
    }
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t old_entry = table + i * 8, new_entry = fresh + i * 8;
      REX_STORE_U32(new_entry, old_entry + REX_LOAD_U32(old_entry) - new_entry);
      REX_STORE_U32(new_entry + 4, REX_LOAD_U32(old_entry + 4));
    }
    REX_STORE_U32(pack, fresh - pack);
    g_new_table = fresh;
    g_new_capacity = capacity;
    REXLOG_INFO("ts3 pause rows (table): {} entries moved {:08X} -> {:08X}", count, table, fresh);
  }
  if (count >= g_new_capacity) {
    return;
  }
  const uint32_t entry = g_new_table + count * 8;
  REX_STORE_U32(entry, object - entry);
  REX_STORE_U32(entry + 4, type);
  REX_STORE_U32(pack + 4, count + 1);
  REXLOG_INFO("ts3 pause rows (table): entry {} = {:08X} type {:08X}", count, object, type);
}

uint32_t PackEntryType(uint8_t* base, uint32_t pack, uint32_t object) {
  const uint32_t table = pack + REX_LOAD_U32(pack);
  const uint32_t count = REX_LOAD_U32(pack + 4);
  for (uint32_t i = 0; i < count && i < 100000; ++i) {
    const uint32_t entry = table + i * 8;
    if (entry + REX_LOAD_U32(entry) == object) {
      return REX_LOAD_U32(entry + 4);
    }
  }
  return 0xFFFFFFFF;
}

// The end of the pack's last object (for relocating copies).
uint32_t PackEnd(uint8_t* base, uint32_t pack) {
  const uint32_t table = pack + REX_LOAD_U32(pack);
  const uint32_t count = REX_LOAD_U32(pack + 4);
  if (g_pack_end && table == g_new_table) {
    return g_pack_end;
  }
  uint32_t end = table + count * 8;
  for (uint32_t i = 0; i < count && i < 100000; ++i) {
    const uint32_t entry = table + i * 8;
    end = std::max(end, entry + REX_LOAD_U32(entry));
  }
  return end + 0x10000;
}

uint32_t PackObjectSize(uint8_t* base, uint32_t pack, uint32_t object) {
  const uint32_t table = pack + REX_LOAD_U32(pack);
  const uint32_t count = REX_LOAD_U32(pack + 4);
  uint32_t next = 0;
  for (uint32_t i = 0; i < count && i < 100000; ++i) {
    const uint32_t entry = table + i * 8;
    const uint32_t at = entry + REX_LOAD_U32(entry);
    if (at > object && at - object < 0x100000 && (!next || at < next)) {
      next = at;
    }
  }
  return next ? next - object : 0;
}

REXCVAR_DEFINE_BOOL(ts3_pause_pack_log, false, "Top Spin 3/Debug",
                    "Research (with ts3_pause_rows_own): log every key the pause scene's pack is asked for");

REX_HOOK_RAW(sub_82811E28) {
  const uint32_t manager = ctx.r3.u32, key_at = ctx.r4.u32;
  __imp__sub_82811E28(ctx, base);
  if (!REXCVAR_GET(ts3_pause_rows_own)) {
    return;
  }
  const uint32_t pack = REX_LOAD_U32(manager + 0x488);
  if (!pack || pack != g_pause_pack.load()) {
    return;
  }
  const std::string key = GuestString(base, key_at, 96);
  if (REXCVAR_GET(ts3_pause_pack_log)) {
    REXLOG_INFO("ts3 pause pack: '{}' -> {:08X} (type {:08X})", key, ctx.r3.u32,
                ctx.r3.u32 ? PackEntryType(base, pack, ctx.r3.u32) : 0);
  }
  if (key.rfind("TIGSettingButton_", 0) != 0) {
    return;
  }
  {
    std::lock_guard lock(g_clone_mutex);
    if (g_clones_pack != pack) {  // a new match: a new pack
      g_clones_pack = pack;
      g_pack_end = 0;
      g_new_table = 0;
      g_clones.clear();
      g_pristine.clear();
      g_stock_object.clear();
    }
    if (ctx.r3.u32) {
      // A stock object: keep it as the pack has it, the first time it is asked for.
      if (!g_pristine.count(key)) {
        const uint32_t size = PackObjectSize(base, pack, ctx.r3.u32);
        if (size && size <= 0x10000) {
          g_pristine[key].assign(base + ctx.r3.u32, base + ctx.r3.u32 + size);
        }
      }
      const size_t u = key.find('_', 17);
      const int n = std::atoi(key.c_str() + 17);
      const int per = u != std::string::npos && key.compare(u, std::string::npos, "_BouttonText") == 0 ? 2 : 1;
      if (REXCVAR_GET(ts3_pause_rows_swap) && u != std::string::npos && n < 2 * per && g_pristine.count(key)) {
        // The stock row gets a copy; the pack object is kept for the new row.
        if (auto it = g_clones.find(key); it != g_clones.end()) {
          ctx.r3.u64 = it->second;
          return;
        }
        const auto& bytes = g_pristine[key];
        const uint32_t clone = rex::system::kernel_memory()->SystemHeapAlloc(uint32_t(bytes.size()), 0x80);
        if (clone) {
          std::memcpy(base + clone, bytes.data(), bytes.size());
          g_stock_object[key] = ctx.r3.u32;
          g_clones[key] = clone;
          REXLOG_INFO("ts3 pause rows (swap): stock '{}' gets a copy {:08X} of {:08X}", key, clone, ctx.r3.u32);
          ctx.r3.u64 = clone;
        }
      }
      return;
    }
  }
  const size_t under = key.find('_', 17);
  if (under == std::string::npos) {
    return;
  }
  const int n = std::atoi(key.c_str() + 17);
  const int per_copy = key.compare(under, std::string::npos, "_BouttonText") == 0 ? 2 : 1;
  if (n < 4 * per_copy) {
    return;
  }
  {
    std::lock_guard lock(g_clone_mutex);
    if (auto it = g_clones.find(key); it != g_clones.end()) {
      ctx.r3.u64 = it->second;
      return;
    }
  }
  // The stock object: the same call for the source key, in a scratch string on the guest stack.
  std::string source = fmt::format("TIGSettingButton_{}{}", n - 4 * per_copy, key.substr(under));
  const bool borrow = REXCVAR_GET(ts3_pause_rows_borrow);
  if (borrow) {
    // Copy 4 (PC SETTINGS) and 5 (EXIT GAME): the label takes a hidden arrow of RESUME MATCH's row
    // (copy 0) / EXIT MATCH's row (copy 3); the value text none; the focus mark and bar EXIT MATCH's.
    const int copy = n / per_copy;
    if (per_copy == 2) {
      if (n % 2) {
        ctx.r3.u64 = 0;
        return;
      }
      source = fmt::format("TArrowsLeftRight_{}_LeftArrow", copy == 4 ? 0 : 3);
    } else {
      source = fmt::format("TIGSettingButton_3{}", key.substr(under));
    }
  }
  if (REXCVAR_GET(ts3_pause_rows_swap)) {
    std::lock_guard lock(g_clone_mutex);
    if (auto it = g_stock_object.find(source); it != g_stock_object.end()) {
      REXLOG_INFO("ts3 pause rows (swap): new '{}' gets the pack object {:08X} of '{}'", key, it->second, source);
      g_clones[key] = it->second;
      ctx.r3.u64 = it->second;
      return;
    }
  }
  const uint32_t scratch = ctx.r1.u32 - 0x400;
  for (size_t i = 0; i <= source.size(); ++i) {
    REX_STORE_U8(scratch + uint32_t(i), i < source.size() ? uint8_t(source[i]) : 0);
  }
  const uint32_t saved_r1 = ctx.r1.u32;
  ctx.r1.u64 = scratch - 0x100;
  ctx.r3.u64 = manager;
  ctx.r4.u64 = scratch;
  __imp__sub_82811E28(ctx, base);
  ctx.r1.u64 = saved_r1;
  const uint32_t object = ctx.r3.u32;
  if (borrow) {
    REXLOG_INFO("ts3 pause rows (borrow): '{}' gets '{}' {:08X} (type {:08X})", key, source, object,
                object ? PackEntryType(base, pack, object) : 0);
    std::lock_guard lock(g_clone_mutex);
    g_clones[key] = object;
    ctx.r3.u64 = object;
    return;
  }
  const uint32_t size = object ? PackObjectSize(base, pack, object) : 0;
  if (!object || !size || size > 0x10000) {
    REXLOG_WARN("ts3 pause rows: no object to copy for '{}' (source {:08X}, {} bytes)", key, object, size);
    ctx.r3.u64 = 0;
    return;
  }
  const uint32_t clone = rex::system::kernel_memory()->SystemHeapAlloc(size, 0x80);
  if (!clone) {
    ctx.r3.u64 = 0;
    return;
  }
  {
    std::lock_guard lock(g_clone_mutex);
    auto it = g_pristine.find(source);
    if (it != g_pristine.end() && it->second.size() == size) {
      std::memcpy(base + clone, it->second.data(), size);
    } else {
      std::memcpy(base + clone, base + object, size);
      REXLOG_WARN("ts3 pause rows: no first-lookup copy of '{}'; copying it as it is now", source);
    }
  }
  // Relocate: a field holding an offset from itself to elsewhere in the pack keeps pointing there; a
  // field holding the address of a place in the object points into the copy.
  const uint32_t pack_end = PackEnd(base, pack);
  if (!g_pack_end) {
    g_pack_end = pack_end;
  }
  uint32_t relative = 0, absolute = 0;
  for (uint32_t at = 0; at + 4 <= size; at += 4) {
    const uint32_t v = REX_LOAD_U32(object + at);
    const uint32_t target = object + at + v;
    if (v && v < 0x01000000 && target >= pack && target < pack_end &&
        (target < object || target >= object + size)) {
      REX_STORE_U32(clone + at, target - (clone + at));
      ++relative;
    } else if (v >= object && v < object + size) {
      REX_STORE_U32(clone + at, clone + (v - object));
      ++absolute;
    }
  }
  REXLOG_INFO("ts3 pause rows: '{}' gets a copy of '{}' ({} bytes, {:08X} -> {:08X}; {} relative and {} "
              "absolute fields moved; first words {:08X} {:08X} {:08X} {:08X} {:08X} {:08X} {:08X} {:08X})",
              key, source, size, object, clone, relative, absolute, REX_LOAD_U32(object),
              REX_LOAD_U32(object + 4), REX_LOAD_U32(object + 8), REX_LOAD_U32(object + 12),
              REX_LOAD_U32(object + 16), REX_LOAD_U32(object + 20), REX_LOAD_U32(object + 24),
              REX_LOAD_U32(object + 28));
  {
    std::lock_guard lock(g_clone_mutex);
    g_clones[key] = clone;
    if (REXCVAR_GET(ts3_pause_rows_table)) {
      AddPackEntry(base, pack, clone, PackEntryType(base, pack, object));
    }
  }
  ctx.r3.u64 = clone;
}

// Research (ts3_lua_trace): "ts3:watch <hex node>" logs the next call of the text draw method
// sub_822F6D60 for that node: its draw context (r4) and the node's fields.
std::mutex g_watch_mutex;
std::set<uint32_t> g_watch;

REXCVAR_DEFINE_INT32(ts3_text_log, 0, "Top Spin 3/Debug",
                     "Research: log the next N text draws (node, the draw's matrix, the text box, its text "
                     "if found); set it from an input script on the screen to look at");

namespace {
// A guest UTF-16BE string at `at`, as ASCII ('?' for others), up to n characters; empty if not text-like.
std::string GuestUtf16(uint8_t* base, uint32_t at, int n) {
  if (at < 0x40000000 || at >= 0xE0000000 || (at & 1)) {
    return {};
  }
#ifdef _WIN32
  MEMORY_BASIC_INFORMATION info = {};
  if (!VirtualQuery(base + at, &info, sizeof(info)) || info.State != MEM_COMMIT ||
      (info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) ||
      static_cast<uint8_t*>(info.BaseAddress) + info.RegionSize < base + at + n * 2 + 2) {
    return {};
  }
#endif
  std::string out;
  for (int i = 0; i < n; ++i) {
    const uint16_t c = REX_LOAD_U16(at + i * 2);
    if (!c) {
      break;
    }
    if (c < 0x20 || (c > 0x7E && c < 0x2000)) {
      return out.size() >= 2 ? out : std::string();
    }
    out += c <= 0x7E ? char(c) : '#';
  }
  return out;
}
float GuestFloat(uint8_t* base, uint32_t at) {
  const uint32_t u = REX_LOAD_U32(at);
  float f;
  std::memcpy(&f, &u, 4);
  return f;
}
}  // namespace

namespace {
// Whether guest [at, at + size) is committed memory; regions checked once are remembered.
bool GuestReadable(uint8_t* base, uint32_t at, uint32_t size) {
  if (at < 0x40000000 || at >= 0xE0000000 || at + size < at) {
    return false;
  }
#ifdef _WIN32
  thread_local std::vector<std::pair<uint32_t, uint32_t>> good;  // [start, end)
  for (const auto& [start, end] : good) {
    if (at >= start && at + size <= end) {
      return true;
    }
  }
  MEMORY_BASIC_INFORMATION info = {};
  if (!VirtualQuery(base + at, &info, sizeof(info)) || info.State != MEM_COMMIT ||
      (info.Protect & (PAGE_NOACCESS | PAGE_GUARD))) {
    return false;
  }
  const uint64_t start = uint64_t(static_cast<uint8_t*>(info.BaseAddress) - base);
  const uint64_t end = start + info.RegionSize;
  if (at + uint64_t(size) > end) {
    return false;
  }
  if (good.size() > 256) {
    good.clear();
  }
  good.emplace_back(uint32_t(start), uint32_t(std::min<uint64_t>(end, 0xFFFFFFFFull)));
#endif
  return true;
}

// The text draw, for the menu mouse (topspin3_mouse.cpp).
void ReportTextDraw(uint8_t* base, uint32_t node, uint32_t context) {
  if (!GuestReadable(base, node, 0x50) || !GuestReadable(base, context, 0x60)) {
    return;
  }
  ts3::DrawnText t;
  t.node = node;
  const float s = GuestFloat(base, context), tx = GuestFloat(base, context + 0x30),
              ty = GuestFloat(base, context + 0x34);
  const float bx0 = GuestFloat(base, node + 0x3C), bx1 = GuestFloat(base, node + 0x40),
              by0 = GuestFloat(base, node + 0x44), by1 = GuestFloat(base, node + 0x48);
  if (!std::isfinite(s) || !std::isfinite(tx) || !std::isfinite(ty) || std::fabs(s) > 100.0f) {
    return;
  }
  t.x0 = tx + s * std::min(bx0, bx1);
  t.x1 = tx + s * std::max(bx0, bx1);
  t.y0 = ty + s * std::min(by0, by1);
  t.y1 = ty + s * std::max(by0, by1);
  if (const uint32_t text = REX_LOAD_U32(node + 0x34); GuestReadable(base, text, 4)) {
    const uint16_t c0 = REX_LOAD_U16(text), c1 = REX_LOAD_U16(text + 2);
    t.glyph = c0 >= 0x2100 && c0 < 0x2150 && c1 == 0;
    t.a_button = t.glyph && (c0 == 0x2123 || c0 == 0x214D);
    t.first_char = c0;
    if (const uint32_t length = GuestReadable(base, text - 12, 4) ? REX_LOAD_U32(text - 12) : 0;
        length >= 2 && length < 256 && GuestReadable(base, text, length * 2)) {
      for (uint32_t i = 0; i < length; ++i) {
        const uint16_t c = REX_LOAD_U16(text + i * 2);
        t.start_prompt = t.start_prompt || c == 0x212B;
        t.back_prompt = t.back_prompt || c == 0x2124;
        t.x_prompt = t.x_prompt || c == 0x2125;
        t.y_prompt = t.y_prompt || c == 0x2126;
      }
    }
  }
  for (uint32_t up = REX_LOAD_U32(node + 0x10); t.ancestors.size() < 24 && GuestReadable(base, up, 0x14);
       up = REX_LOAD_U32(up + 0x10)) {
    t.ancestors.push_back(up);
  }
  ts3::OnTextDrawn(std::move(t));
}
}  // namespace

REXCVAR_DEFINE_STRING(ts3_key_prompts, "auto", "Top Spin 3",
                      "Button pictures in the game's prompts: auto (the bound keys' names while the keyboard / "
                      "mouse is the device last used; while a controller is, its own buttons: PlayStation "
                      "pictures from the game's font, Switch letters, else the console's), keyboard, pad "
                      "(always the console's), playstation, nintendo");
REXCVAR_DECLARE(std::string, keybind_a);
REXCVAR_DECLARE(std::string, keybind_b);
REXCVAR_DECLARE(std::string, keybind_x);
REXCVAR_DECLARE(std::string, keybind_y);
REXCVAR_DECLARE(std::string, keybind_left_trigger);
REXCVAR_DECLARE(std::string, keybind_right_trigger);
REXCVAR_DECLARE(std::string, keybind_start);
REXCVAR_DECLARE(std::string, keybind_back);
REXCVAR_DECLARE(std::string, keybind_rstick_up);
REXCVAR_DECLARE(std::string, keybind_rstick_left);
REXCVAR_DECLARE(std::string, keybind_rstick_down);
REXCVAR_DECLARE(std::string, keybind_rstick_right);

namespace {
// The first key of a binding, as the prompt shows it.
std::string KeyLabel(const std::string& bind) {
  std::string key = bind.substr(0, bind.find(','));
  static const std::pair<const char*, const char*> kNames[] = {
      {"Return", "ENTER"}, {"Escape", "ESC"}, {"Space", "SPACE"}, {"Backspace", "BACKSPACE"},
      {"Tab", "TAB"}, {"LMB", "CLICK"}, {"RMB", "RIGHT CLICK"}, {"Up", "UP"}, {"Down", "DOWN"},
      {"Left", "LEFT"}, {"Right", "RIGHT"}};
  for (const auto& [from, to] : kNames) {
    if (key == from) {
      return to;
    }
  }
  std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return char(std::toupper(c)); });
  return key;
}

// `preferred` if the binding has it, else the binding's first key, as the prompt shows it.
std::string KeyLabelPreferring(const std::string& bind, const char* preferred) {
  size_t start = 0;
  while (start <= bind.size()) {
    const size_t end = std::min(bind.find(',', start), bind.size());
    if (bind.compare(start, end - start, preferred) == 0) {
      return KeyLabel(preferred);
    }
    start = end + 1;
  }
  return KeyLabel(bind);
}

// The prompt text for a glyph, or empty to keep the game's own picture.
REXCVAR_DEFINE_STRING(ts3_key_prompt_open, "[", "Top Spin 3", "Keyboard prompts: text before a key's name");
REXCVAR_DEFINE_STRING(ts3_key_prompt_close, "]", "Top Spin 3", "Keyboard prompts: text after a key's name");
std::string KeyPromptFor(uint16_t glyph, bool sentence) {
  const std::string open = REXCVAR_GET(ts3_key_prompt_open), close = REXCVAR_GET(ts3_key_prompt_close);
  auto wrap = [&](const std::string& key) { return open + key + close; };
  // Prompts in capitals are the menus': they name keys that do it on every screen (Enter picks,
  // Backspace backs, P is START; Escape is also back in row menus and START elsewhere, but naming it
  // would depend on which). Sentences (the tutorials) name the shot keys.
  if (!sentence && glyph == 0x2123) {
    return wrap(KeyLabelPreferring(REXCVAR_GET(keybind_a), "Return"));
  }
  if (!sentence && glyph == 0x2124) {
    return wrap(KeyLabelPreferring(REXCVAR_GET(keybind_b), "Backspace"));
  }
  switch (glyph) {
    case 0x212B: return wrap(KeyLabelPreferring(REXCVAR_GET(keybind_start), "P"));  // START
    case 0x212C: return wrap(KeyLabel(REXCVAR_GET(keybind_back)));
    case 0x2123: return wrap(KeyLabel(REXCVAR_GET(keybind_a)));
    case 0x2124: return wrap(KeyLabel(REXCVAR_GET(keybind_b)));
    case 0x2125: return wrap(KeyLabel(REXCVAR_GET(keybind_x)));
    case 0x2126: return wrap(KeyLabel(REXCVAR_GET(keybind_y)));
    case 0x212E: return wrap(KeyLabel(REXCVAR_GET(keybind_left_trigger)));
    case 0x212F: return wrap(KeyLabel(REXCVAR_GET(keybind_right_trigger)));
    case 0x214C: return wrap("ARROWS");  // left stick: move and aim
    case 0x214B:                     // right stick
      return wrap(KeyLabel(REXCVAR_GET(keybind_rstick_up)) + KeyLabel(REXCVAR_GET(keybind_rstick_left)) +
                  KeyLabel(REXCVAR_GET(keybind_rstick_down)) + KeyLabel(REXCVAR_GET(keybind_rstick_right)));
    default: return {};
  }
}

// Which button pictures the prompts show now.
enum PromptMode { kPromptXbox = 0, kPromptKeys, kPromptPlayStation, kPromptNintendo };
int CurrentPromptMode() {
  const std::string& prompts = REXCVAR_GET(ts3_key_prompts);
  if (prompts == "keyboard") return kPromptKeys;
  if (prompts == "playstation") return kPromptPlayStation;
  if (prompts == "nintendo") return kPromptNintendo;
  if (prompts != "auto") return kPromptXbox;
  if (rex::input::KeyboardLastUsed(0)) return kPromptKeys;
  switch (rex::input::PromptFamily()) {  // the input layer: the device touched last, or input_prompts
    case rex::input::InputFamily::kKeyboardMouse: return kPromptKeys;
    case rex::input::InputFamily::kPlayStation: return kPromptPlayStation;
    case rex::input::InputFamily::kNintendo: return kPromptNintendo;
    default: return kPromptXbox;  // Xbox, Steam Controller / Deck (ABXY as on Xbox)
  }
}

bool IsButtonGlyph(char16_t c) { return (c >= 0x2123 && c <= 0x214C) || c == 0xFB04 || c == 0xFB05; }

// A console button glyph as the pad in hand shows it. The game's fonts (Enigmatic_22, Kimberly*_28 in
// Core.arc) carry the PlayStation pictures too (U+FB16..FB21, NOTES 30). Switch: the same Xbox circles
// with the letter printed at that place on a Switch pad (B bottom, A right, Y left, X top).
char16_t PadGlyph(char16_t c, int mode) {
  if (mode == kPromptPlayStation) {
    switch (c) {
      case 0x2123: return 0xFB16;  // A -> cross
      case 0x2124: return 0xFB17;  // B -> circle
      case 0x2125: return 0xFB18;  // X -> square
      case 0x2126: return 0xFB19;  // Y -> triangle
      case 0x212B: return 0xFB1A;  // START -> START
      case 0x212C: return 0xFB1B;  // BACK -> SELECT
      case 0x212E: return 0xFB1D;  // LT -> L2
      case 0x212F: return 0xFB1C;  // RT -> R2
      case 0xFB04: return 0xFB21;  // LB -> L1
      case 0xFB05: return 0xFB20;  // RB -> R1
      case 0x214C: return 0xFB1E;  // left stick -> L
      case 0x214B: return 0xFB1F;  // right stick -> R
      default: return c;
    }
  }
  if (mode == kPromptNintendo) {
    switch (c) {
      case 0x2123: return 0x2124;
      case 0x2124: return 0x2123;
      case 0x2125: return 0x2126;
      case 0x2126: return 0x2125;
      default: return c;
    }
  }
  return c;
}

// A copy of the game's text (guest UTF-16BE at `text`) with its button glyphs as key names (mode
// kPromptKeys) or as the pad in hand's pictures, in guest memory; 0 if it has none to change. Copies are
// kept per text address, mode and contents.
uint32_t GuestCountedCopy(uint8_t* base, uint32_t like, const std::u16string& out);

uint32_t KeyPromptText(uint8_t* base, uint32_t text, int mode) {
  if (!GuestReadable(base, text, 2)) {
    return 0;
  }
  std::u16string source;
  bool any = false;
  const uint32_t length = GuestReadable(base, text - 12, 4) ? REX_LOAD_U32(text - 12) : 0;
  if (length == 0 || length > 512) {
    return 0;
  }
  for (uint32_t i = 0; i < length; ++i) {
    if ((i & 0x3F) == 0 && !GuestReadable(base, text + i * 2, 0x80)) {
      if (!GuestReadable(base, text + i * 2, 2)) {
        return 0;
      }
    }
    const uint16_t c = REX_LOAD_U16(text + i * 2);
    if (!c) {
      break;
    }
    any = any || IsButtonGlyph(char16_t(c));
    source.push_back(char16_t(c));
  }
  // A lone glyph is a focus mark beside a row (on a white bar): with keys, the game's own picture stays.
  if (!any || (mode == kPromptKeys && source.size() < 2)) {
    return 0;
  }
  const bool sentence = std::any_of(source.begin(), source.end(), [](char16_t c) { return c >= u'a' && c <= u'z'; });
  struct Copy {
    std::u16string source;
    int mode;
    uint32_t guest;
  };
  static std::unordered_map<uint32_t, Copy> copies;
  static std::string bindings_seen;
  const std::string bindings = REXCVAR_GET(keybind_start) + REXCVAR_GET(keybind_back) + REXCVAR_GET(keybind_a) +
                               REXCVAR_GET(keybind_b) + REXCVAR_GET(keybind_x) +
                               REXCVAR_GET(keybind_y) + REXCVAR_GET(keybind_left_trigger) +
                               REXCVAR_GET(keybind_right_trigger) + REXCVAR_GET(keybind_rstick_up);
  if (bindings != bindings_seen) {
    copies.clear();  // rebound keys: build again (the old guest copies are left; a few bytes each)
    bindings_seen = bindings;
  }

  if (auto it = copies.find(text); it != copies.end() && it->second.source == source && it->second.mode == mode) {
    return it->second.guest;
  }
  std::u16string out;
  for (char16_t c : source) {
    if (mode != kPromptKeys) {
      out.push_back(PadGlyph(c, mode));
      continue;
    }
    const std::string key = c >= 0x2123 && c <= 0x214C ? KeyPromptFor(uint16_t(c), sentence) : std::string();
    if (key.empty()) {
      out.push_back(c);
    } else {
      out.append(key.begin(), key.end());
    }
  }
  if (out == source) {
    return 0;
  }
  // The game's strings are counted: 16 bytes before the characters hold its allocator, the length,
  // the capacity and a reference count (run txt6). The copy gets the same, its count pinned high so
  // nothing frees it.
  const uint32_t guest = GuestCountedCopy(base, text, out);
  if (!guest) {
    return 0;
  }
  if (copies.size() > 2048) {
    copies.clear();
  }
  copies[text] = {std::move(source), mode, guest};
  return guest;
}
// Draws text node `node` with the string `swap` in place of its own. The draw keeps a built picture of
// a text (its render object, node+0x68) and builds it again only while node+0x6C is 1 (the "text
// changed" flag the game sets, cleared by the draw: sub_822F6D60 at 822F6EDC / 822F6FC0), so the flag
// is set whenever the string drawn for the node is not the one drawn last.
std::mutex g_swap_mutex;
std::unordered_map<uint32_t, uint32_t> g_swapped;  // node -> string drawn last; nodes ever swapped
std::atomic<bool> g_swapped_any{false};

void MarkIfChanged(uint8_t* base, uint32_t node, uint32_t now, bool swapping) {
  if (!REX_LOAD_U32(node + 0x68)) {
    return;  // no built picture: the draw lays the text out each time
  }
  std::lock_guard lock(g_swap_mutex);
  auto it = g_swapped.find(node);
  if (it == g_swapped.end()) {
    if (!swapping) {
      return;
    }
    if (g_swapped.size() > 8192) {
      g_swapped.clear();
    }
    g_swapped.emplace(node, now);
    g_swapped_any = true;
    REX_STORE_U8(node + 0x6C, 1);
  } else if (it->second != now) {
    it->second = now;
    REX_STORE_U8(node + 0x6C, 1);
  }
}

void DrawTextSwapped(PPCContext& ctx, uint8_t* base, uint32_t node, uint32_t swap) {
  const uint32_t own = REX_LOAD_U32(node + 0x34);
  MarkIfChanged(base, node, swap, true);
  REX_STORE_U32(node + 0x34, swap);
  __imp__sub_822F6D60(ctx, base);
  REX_STORE_U32(node + 0x34, own);
}

// A copy of the game's counted string at `like` (its header: run txt6) holding `out`, or 0.
uint32_t GuestCountedCopy(uint8_t* base, uint32_t like, const std::u16string& out) {
  if (!GuestReadable(base, like - 16, 16)) {
    return 0;
  }
  const uint32_t size = 16 + uint32_t(out.size() + 1) * 2;
  const uint32_t block = rex::system::kernel_memory()->SystemHeapAlloc(size);
  if (!block) {
    return 0;
  }
  const uint32_t guest = block + 16;
  REX_STORE_U32(block, REX_LOAD_U32(like - 16));
  REX_STORE_U32(block + 4, uint32_t(out.size()));
  REX_STORE_U32(block + 8, uint32_t(out.size()));
  REX_STORE_U32(block + 12, 0x10000000);
  for (size_t i = 0; i < out.size(); ++i) {
    REX_STORE_U16(guest + uint32_t(i) * 2, uint16_t(out[i]));
  }
  REX_STORE_U16(guest + uint32_t(out.size()) * 2, 0);
  return guest;
}

// PC SETTINGS: the choice a value list of the open page shows, for a text under it (the list's item
// text is six nodes below the list, run optq1), as a game string; 0 for any other text.
uint32_t PcValueText(uint8_t* base, uint32_t node) {
  const uint32_t text = REX_LOAD_U32(node + 0x34);
  if (!GuestReadable(base, text - 16, 18)) {
    return 0;
  }
  std::string value;
  {
    std::lock_guard lock(g_pc_mutex);
    // A text control's own node (the bottom bar's help, the message box's text), else a value list
    // above the text.
    if (auto it = g_pc_values.find(node); it != g_pc_values.end()) {
      value = it->second;
    }
    uint32_t up = node;
    for (int depth = 0; depth < 8 && value.empty(); ++depth) {
      if (!GuestReadable(base, up + 0x10, 4)) {
        return 0;
      }
      up = REX_LOAD_U32(up + 0x10);
      if (up < 0x40000000 || up >= 0xE0000000) {
        return 0;
      }
      if (auto it = g_pc_values.find(up); it != g_pc_values.end()) {
        value = it->second;
      }
    }
  }
  if (value.empty()) {
    return 0;
  }
  // {A} {B} {X} {Y}: the game's button pictures (its glyphs U+2123..U+2126), or the keys' names as the
  // game's own prompts show them while the keyboard is in use (KeyPromptText; the port's copies are
  // below 0x40000000, which it doesn't read: run pa5k).
  const int mode = CurrentPromptMode();
  const bool keys = mode == kPromptKeys;
  std::u16string out;
  for (size_t i = 0; i < value.size(); ++i) {
    if (value[i] == '{' && i + 2 < value.size() && value[i + 2] == '}' &&
        std::string_view("ABXY").contains(value[i + 1])) {
      const uint16_t glyph = uint16_t(0x2123 + std::string_view("ABXY").find(value[i + 1]));
      const std::string key = keys ? KeyPromptFor(glyph, false) : std::string();
      if (key.empty()) {
        out += PadGlyph(char16_t(glyph), mode);
      } else {
        out.append(key.begin(), key.end());
      }
      i += 2;
    } else {
      out += char16_t(static_cast<unsigned char>(value[i]));
    }
  }
  static std::mutex copies_mutex;
  static std::unordered_map<std::u16string, uint32_t> copies;  // one guest copy per text, kept
  std::lock_guard lock(copies_mutex);
  if (auto it = copies.find(out); it != copies.end()) {
    return it->second;
  }
  const uint32_t guest = GuestCountedCopy(base, text, out);
  if (guest && copies.size() < 4096) {
    copies[out] = guest;
  }
  return guest;
}

}  // namespace

REX_HOOK_RAW(sub_822F6D60) {
  const uint32_t node = ctx.r3.u32, context = ctx.r4.u32;
  if (ts3::MenuMouseEnabled()) {
    ReportTextDraw(base, node, context);
  }
  if (g_pc_later_any.load(std::memory_order_relaxed)) {
    uint32_t state = 0;
    {
      std::lock_guard lock(g_pc_mutex);
      if (std::chrono::steady_clock::now() >= g_pc_later_at) {
        state = g_pc_later_state;
        g_pc_later_any = false;
      }
    }
    if (state) {
      const auto saved = ctx;
      const uint32_t status = RunLua(ctx, base, state,
                                     "local f = TS3PcLater TS3PcLater = nil if f then local old = currentScene "
                                     "currentScene = Scenes.SMainMenu f() currentScene = old end");
      ctx = saved;
      REXLOG_INFO("ts3 pc: later step ran ({})", status);
    }
  }
  if (g_pc_values_any.load(std::memory_order_relaxed) && GuestReadable(base, node + 0x10, 0x28)) {
    if (uint32_t value = PcValueText(base, node)) {
      DrawTextSwapped(ctx, base, node, value);
      return;
    }
  }
  const int prompt_mode = CurrentPromptMode();
  if (prompt_mode != kPromptXbox && GuestReadable(base, node + 0x34, 4)) {
    const uint32_t text = REX_LOAD_U32(node + 0x34);
    if (const uint32_t prompt = KeyPromptText(base, text, prompt_mode)) {
      DrawTextSwapped(ctx, base, node, prompt);
      return;
    }
  }
  if (REXCVAR_GET(ts3_text_log) > 0) {
    REXCVAR_SET(ts3_text_log, REXCVAR_GET(ts3_text_log) - 1);
    std::string texts;
    for (uint32_t off = 0x20; off < 0x70; off += 4) {
      const std::string t = GuestUtf16(base, REX_LOAD_U32(node + off), 40);
      if (!t.empty()) {
        texts += fmt::format(" +{:02X}'{}'", off, t);
      }
    }
    std::string chain;
    uint32_t up = REX_LOAD_U32(context + 0x54);
    for (int depth = 0; depth < 10 && up >= 0x40000000 && up < 0xE0000000; ++depth) {
      chain += fmt::format(" | {:08X} {:.3f} {:.3f} {:.3f} {:.3f} t {:.2f} {:.2f}", up, GuestFloat(base, up),
                           GuestFloat(base, up + 4), GuestFloat(base, up + 0x10), GuestFloat(base, up + 0x14),
                           GuestFloat(base, up + 0x30), GuestFloat(base, up + 0x34));
      up = REX_LOAD_U32(up + 0x54);
    }
    texts += chain;
    if (const uint32_t tp = REX_LOAD_U32(node + 0x34); GuestReadable(base, tp - 16, 48)) {
      texts += fmt::format(" || text-16: {:08X} {:08X} {:08X} {:08X} | {:08X} {:08X}", REX_LOAD_U32(tp - 16),
                           REX_LOAD_U32(tp - 12), REX_LOAD_U32(tp - 8), REX_LOAD_U32(tp - 4), REX_LOAD_U32(tp),
                           REX_LOAD_U32(tp + 4));
    }
    texts += fmt::format(" node+20: {:08X} {:08X} {:08X} {:08X} {:08X} +38 {:08X} +4C {:08X} {:08X} {:08X} {:08X}",
                         REX_LOAD_U32(node + 0x20), REX_LOAD_U32(node + 0x24), REX_LOAD_U32(node + 0x28),
                         REX_LOAD_U32(node + 0x2C), REX_LOAD_U32(node + 0x30), REX_LOAD_U32(node + 0x38),
                         REX_LOAD_U32(node + 0x4C), REX_LOAD_U32(node + 0x50), REX_LOAD_U32(node + 0x54),
                         REX_LOAD_U32(node + 0x58));
    texts += " || up";
    for (uint32_t up_node = REX_LOAD_U32(node + 0x10), n = 0; n < 6 && up_node >= 0x40000000 && up_node < 0xE0000000;
         ++n, up_node = REX_LOAD_U32(up_node + 0x10)) {
      texts += fmt::format(" {:08X}", up_node);
    }
    REXLOG_INFO("ts3 textdraw {:08X} m {:.3f} {:.3f} {:.3f} {:.3f} t {:.2f} {:.2f} box {:.1f} {:.1f} {:.1f} {:.1f}{}",
                node, GuestFloat(base, context), GuestFloat(base, context + 4), GuestFloat(base, context + 0x10),
                GuestFloat(base, context + 0x14), GuestFloat(base, context + 0x30), GuestFloat(base, context + 0x34),
                GuestFloat(base, node + 0x3C), GuestFloat(base, node + 0x40), GuestFloat(base, node + 0x44),
                GuestFloat(base, node + 0x48), texts);
  }
  bool watched = false;
  if (REXCVAR_GET(ts3_lua_trace)) {
    std::lock_guard lock(g_watch_mutex);
    watched = g_watch.erase(node) != 0;
  }
  if (watched) {
    auto line = [&](uint32_t at, uint32_t size) {
      std::string text;
      for (uint32_t w = 0; w < size; w += 4) {
        text += fmt::format(" {:08X}", REX_LOAD_U32(at + w));
      }
      return text;
    };
    REXLOG_INFO("ts3 watch node {:08X} +20:{}", node, line(node + 0x20, 0x50));
    for (uint32_t off = 0; off < 0x100; off += 0x20) {
      REXLOG_INFO("ts3 watch node {:08X} ctx {:08X} +{:02X}:{}", node, context, off,
                  line(context + off, 0x20));
    }
  }
  if (g_swapped_any.load(std::memory_order_relaxed) && GuestReadable(base, node + 0x34, 0x3C)) {
    MarkIfChanged(base, node, REX_LOAD_U32(node + 0x34), false);
  }
  __imp__sub_822F6D60(ctx, base);
}

uint32_t ts3::RunUiLua(PPCContext& ctx, uint8_t* base, const std::string& code) {
  return g_ui_state ? RunLua(ctx, base, g_ui_state, code) : 97;
}

void ts3::QuitGame() {
  std::function<void()> action;
  {
    std::lock_guard lock(g_mutex);
    action = g_actions.quit_game;
  }
  if (action) {
    action();
  }
}

void ts3::SetMenuActions(MenuActions actions) {
  std::lock_guard lock(g_mutex);
  g_actions = std::move(actions);
}
