// topspin3 - the SDK's performance overlay in Top Spin 3's style (NOTES 30): the scoreboard's look, the
// game's own font from the player's Core.arc, and the screen areas the HUD uses.
//
// Font: Core.arc holds the UI fonts as an XPR2 resource of DXT5 textures (512 x 512, Xenos-tiled) and a
// glyph table per font. Both are read on the overlay's thread through the game's file system (a folder
// or the disc image); nothing is written to disk. If any check fails the overlay uses its plain font.

#include "topspin3_overlay.h"

#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/ui/overlay/perf_overlay.h>

#include "topspin3_shader_prep.h"

REXCVAR_DEFINE_BOOL(ts3_overlay_game_font, true, "Top Spin 3",
                    "Performance overlay: the game's own font (Enigmatic_22 from Core.arc); off = the plain font");

namespace ts3 {
namespace {

namespace po = rex::ui::perf_overlay;

rex::Runtime* g_runtime = nullptr;

// Core.arc (the disc's, the only version): offsets of the PAM blocks (tools/arc.py, NOTES 30).
constexpr uint64_t kFontSheetsBlock = 18197910;  // XPR2: BackgroundPurpleStripes, Enigmatic_22, ...
constexpr uint64_t kEnigmaticTableBlock = 18651546;

uint32_t Be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
uint32_t Le32(const uint8_t* p) { return uint32_t(p[3]) << 24 | uint32_t(p[2]) << 16 | uint32_t(p[1]) << 8 | p[0]; }
uint16_t Le16(const uint8_t* p) { return uint16_t(p[1] << 8 | p[0]); }

// Xenia's texture_util GetTiledOffset2D for 2D-tiled surfaces; x, y in blocks, pitch in blocks.
uint32_t TiledOffset2D(uint32_t x, uint32_t y, uint32_t pitch, uint32_t bpb_log2) {
  pitch = (pitch + 31) & ~31u;
  const uint32_t macro = ((x >> 5) + (y >> 5) * (pitch >> 5)) << (bpb_log2 + 7);
  const uint32_t micro = ((x & 7) + ((y & 0xE) << 2)) << bpb_log2;
  const uint32_t offset = macro + ((micro & ~0xFu) << 1) + (micro & 0xF) + ((y & 1) << 4);
  return ((offset & ~0x1FFu) << 3) + ((y & 16) << 7) + ((offset & 0x1C0) << 2) +
         ((((((y & 8) >> 2) + (x >> 3)) & 3) << 6)) + (offset & 0x3F);
}

// The texture named `name` in an XPR2 resource, as 8-bit coverage (its alpha). Only 512 x 512 DXT5
// (format 0x14), 8-in-16 swapped and tiled, as the font sheets are.
bool SheetCoverage(const std::vector<uint8_t>& xpr, const char* name, int& width, int& height,
                   std::vector<uint8_t>& coverage) {
  if (xpr.size() < 16 || std::memcmp(xpr.data(), "XPR2", 4)) {
    return false;
  }
  const uint32_t header = Be32(&xpr[4]), count = Be32(&xpr[12]);
  for (uint32_t i = 0; i < count && 16 + i * 16 + 16 <= xpr.size(); ++i) {
    const uint8_t* e = &xpr[16 + i * 16];
    const uint32_t off = Be32(e + 4), name_off = Be32(e + 12);
    if (std::memcmp(e, "TX2D", 4) || 12 + name_off >= xpr.size() || 12 + off + 52 > xpr.size()) {
      continue;
    }
    const char* n = reinterpret_cast<const char*>(&xpr[12 + name_off]);
    if (std::strncmp(n, name, std::strlen(name) + 1) != 0) {
      continue;
    }
    const uint8_t* t = &xpr[12 + off];
    // 7 header words, then the GPU fetch constant: dword 1 base | endian | format, dword 2 the size.
    const uint32_t w8 = Be32(t + 32), w9 = Be32(t + 36);
    width = int((w9 & 0x1FFF) + 1);
    height = int(((w9 >> 13) & 0x1FFF) + 1);
    const uint32_t data = 12 + header + (w8 & ~0xFFFu);
    if ((w8 & 0x3F) != 0x14 || ((w8 >> 6) & 3) != 1 || width != 512 || height != 512 ||
        data + uint64_t(width) * height > xpr.size()) {  // DXT5: 1 byte a pixel
      return false;
    }
    coverage.assign(size_t(width) * height, 0);
    const uint32_t bw = uint32_t(width) / 4, bh = uint32_t(height) / 4;
    for (uint32_t by = 0; by < bh; ++by) {
      for (uint32_t bx = 0; bx < bw; ++bx) {
        const uint8_t* src = &xpr[data + TiledOffset2D(bx, by, bw, 4)];
        uint8_t b[8];
        for (int k = 0; k < 8; k += 2) {  // 8-in-16 swap
          b[k] = src[k + 1];
          b[k + 1] = src[k];
        }
        const int a0 = b[0], a1 = b[1];
        int alpha[8] = {a0, a1};
        if (a0 > a1) {
          for (int k = 0; k < 6; ++k) alpha[2 + k] = ((6 - k) * a0 + (k + 1) * a1) / 7;
        } else {
          for (int k = 0; k < 4; ++k) alpha[2 + k] = ((4 - k) * a0 + (k + 1) * a1) / 5;
          alpha[6] = 0;
          alpha[7] = 255;
        }
        uint64_t bits = 0;
        for (int k = 0; k < 6; ++k) bits |= uint64_t(b[2 + k]) << (8 * k);
        for (int p = 0; p < 16; ++p) {
          coverage[size_t(by * 4 + p / 4) * width + bx * 4 + p % 4] = uint8_t(alpha[(bits >> (3 * p)) & 7]);
        }
      }
    }
    return true;
  }
  return false;
}

bool ReadGameFontOnce(po::Font& font);

// The overlay asks again while it gets no font: read Core.arc once, keep the answer.
bool ReadGameFont(po::Font& font) {
  static std::mutex mutex;
  static int state = 0;  // 0 not read, 1 read, -1 failed
  static po::Font cached;
  std::lock_guard lock(mutex);
  if (state == 0) {
    state = ReadGameFontOnce(cached) ? 1 : -1;
  }
  if (state > 0) {
    font = cached;
  }
  return state > 0;
}

bool ReadGameFontOnce(po::Font& font) {
  if (!REXCVAR_GET(ts3_overlay_game_font) || !g_runtime) {
    return false;
  }
  std::vector<uint8_t> sheets, table;
  if (!ReadArchiveBlock(g_runtime, "game:\\Core.arc", kFontSheetsBlock, sheets) ||
      !ReadArchiveBlock(g_runtime, "game:\\Core.arc", kEnigmaticTableBlock, table)) {
    REXLOG_WARN("ts3 overlay: Core.arc's font blocks not readable; plain font");
    return false;
  }
  int w = 0, h = 0;
  std::vector<uint8_t> coverage;
  if (!SheetCoverage(sheets, "Enigmatic_22", w, h, coverage)) {
    REXLOG_WARN("ts3 overlay: no Enigmatic_22 sheet in Core.arc; plain font");
    return false;
  }
  // Glyph table, little-endian: version 6, line height 39, sheet 512 x 512, ?, range count; ranges
  // (u16 first, last); glyph count; 28 bytes a glyph: float u0 v0 u1 v1, int16 x offset, width,
  // advance, 3 more.
  if (table.size() < 24 || Le32(&table[0]) != 6 || Le32(&table[8]) != 512 || Le32(&table[12]) != 512) {
    REXLOG_WARN("ts3 overlay: Enigmatic_22's glyph table is not the one expected; plain font");
    return false;
  }
  const uint32_t line = Le32(&table[4]), ranges = Le32(&table[20]);
  size_t p = 24;
  std::vector<uint32_t> codepoints;
  for (uint32_t r = 0; r < ranges && p + 4 <= table.size(); ++r, p += 4) {
    for (uint32_t c = Le16(&table[p]); c <= Le16(&table[p + 2]) && codepoints.size() < 4096; ++c) {
      codepoints.push_back(c);
    }
  }
  if (p + 4 > table.size() || Le32(&table[p]) != codepoints.size() ||
      p + 4 + codepoints.size() * 28 > table.size()) {
    REXLOG_WARN("ts3 overlay: Enigmatic_22's glyph table doesn't add up; plain font");
    return false;
  }
  p += 4;
  font.name = "Top Spin 3 Enigmatic_22";
  font.atlas_width = w;
  font.atlas_height = h;
  font.atlas = std::move(coverage);
  font.pixel_size = float(line);
  for (size_t i = 0; i < codepoints.size(); ++i, p += 28) {
    const uint32_t c = codepoints[i];
    if (!((c >= 32 && c < 127) || c == 0xB0)) {
      continue;  // the overlay needs ASCII and the degree sign
    }
    float uv[4];
    std::memcpy(uv, &table[p], 16);  // little-endian floats, as the host
    po::Font::Glyph g;
    g.codepoint = c;
    g.x = int(uv[0] * w + 0.5f);
    g.y = int(uv[1] * h + 0.5f);
    g.width = int(uv[2] * w + 0.5f) - g.x;
    g.height = int(uv[3] * h + 0.5f) - g.y;
    g.offset_x = float(int16_t(Le16(&table[p + 16])));  // ATG glyph: offset from the pen, width, advance
    g.offset_y = 0.0f;
    g.advance = float(int16_t(Le16(&table[p + 20])));
    font.glyphs.push_back(g);
  }
  REXLOG_INFO("ts3 overlay: font Enigmatic_22 from Core.arc, {} glyphs, line {} px", font.glyphs.size(), line);
  return !font.glyphs.empty();
}

// The HUD's areas in the game's 16:9 picture (NOTES 30, measured at 1280 x 720), every screen kind at
// once: the top-left corner is free in all of them, so the overlay goes there and the rest only
// keeps a long Advanced column off the HUD.
struct Area {
  float x0, y0, x1, y1;
};
constexpr Area kHudAreas[] = {
    {0.071f, 0.853f, 0.25f, 0.917f},   // scoreboard (up to 5 sets)
    {0.15f, 0.03f, 0.85f, 0.12f},      // far player's marker
    {0.762f, 0.089f, 0.932f, 0.146f},  // Y TO REPLAY / replay camera
    {0.325f, 0.478f, 0.675f, 0.527f},  // centre popups
    {0.62f, 0.655f, 0.94f, 0.878f},    // player card
    {0.13f, 0.07f, 0.94f, 0.96f},      // menu panels, School logo, career pages
    {0.07f, 0.89f, 0.12f, 0.92f},      // SKIP / OPTIONS prompts, bottom left
    {0.87f, 0.89f, 0.93f, 0.92f},      // NEXT / Back / CONTINUE, bottom right
    {0.0f, 0.89f, 1.0f, 0.96f},        // the menus' red bottom bar
};

}  // namespace

void SetupPerfOverlay(rex::Runtime* runtime) {
  g_runtime = runtime;
  po::Theme t;
  // The scoreboard: warm light grey cells, black text, a red cell, a near-black outline.
  t.box = 0xBDB4B1FF;          // 189, 180, 177
  t.border = 0x050404FF;       // 5, 4, 4
  t.text = 0x000000FF;
  t.label = 0x9D1506FF;        // the score cell's red, 157, 21, 6
  t.graph_line = 0x9D1506FF;
  t.graph_fill = 0x9D150640;
  t.graph_target = 0x00000060;
  t.graph_spike = 0x9D1506FF;
  t.text_size = 31.0f;         // the scoreboard's row: 0.029 of the height (21 px at 720p)
  t.small_text_size = 24.0f;
  t.border_width = 3.0f;       // 2 px at 720p
  t.corner_radius = 5.0f;
  t.padding_x = 9.0f;
  t.padding_y = 3.0f;
  t.margin = 24.0f;
  t.uppercase = true;          // the HUD's text is capitals
  t.corner = 1;                // top left
  po::SetTheme(t);
  po::SetFontCallback(ReadGameFont);
  po::SetHudAreasCallback([](const po::Screen& screen, std::vector<po::Rect>& areas) {
    for (const Area& a : kHudAreas) {
      areas.push_back(screen.Picture(a.x0, a.y0, a.x1, a.y1));
    }
  });
}

}  // namespace ts3
