// topspin3 - every shader and pipeline built ahead of its first draw.
//
// Top Spin 3 ships HLSL and compiles its shaders while it runs: no compiled shader is in any file
// (NOTES 16). Each one reaches D3D through sub_8237D0E8 (D3D's create-shader for a compiled
// container), at boot and while a match loads, seconds before its first draw. Without help the
// port translates a shader and builds its pipeline at that first draw: on a new player's machine
// 75 pipeline builds and 18 held-back frames from boot to the first point (NOTES 16, run cold2).
//
// tools/make_shader_prep.py turns test runs into topspin3_shader_prep.inc: for each shader, the
// hash of the container microcode it comes from, the vertex fetch words D3D rewrites in it before
// the GPU sees it, and the hash of the result; and the pipeline descriptions (render states and
// shader hashes) recorded on scripted tours. No microcode.
//
// At start the descriptions go into the pipeline cache file, where the GPU code keeps them waiting
// for their shaders. The hook below sees each container the game creates, rebuilds the shaders the
// recipe derives from it (checked against their hashes) and hands them to the GPU code, which
// translates them and builds their pipelines in the background before the first draw.
//
// The hook changes nothing the game sees: the original runs first, untouched.

#include "topspin3_shader_prep.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/interfaces/graphics.h>

#define XXH_INLINE_ALL
#include <xxhash.h>

#include "generated/default/topspin3_init.h"

REXCVAR_DEFINE_BOOL(ts3_prepare_shaders, true, "Top Spin 3",
                    "Build each shader and its pipelines when the game creates the shader, ahead "
                    "of its first draw (first start: no pipeline builds while playing)")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);
REXCVAR_DEFINE_STRING(ts3_shader_probe_dump, "", "Top Spin 3",
                      "Research: append the first 16 KB of each shader container the game creates "
                      "to this file (input of tools/make_shader_prep.py)");

namespace {

struct PrepShader {
  uint64_t source_hash;  // XXH3 of the container microcode (or of the words in default.xex)
  uint64_t hash;         // XXH3 of the microcode the GPU gets
  uint32_t dword_count;
  uint32_t type;         // 0 vertex, 1 pixel
  uint32_t exe_address;  // D3D's own shaders: where they are in default.xex; else 0
  uint32_t patch_first;
  uint32_t patch_count;
};
struct PrepPatch {
  uint32_t word;
  uint32_t value;
};

#include "topspin3_shader_prep.inc"

constexpr size_t kPipelineRecordSize = 68;  // description hash + PipelineDescription
constexpr uint32_t kContainerMagic = 0x102A1100;

std::atomic<rex::system::IGraphicsSystem*> g_graphics{nullptr};
std::atomic<uint32_t> g_given{0}, g_mismatched{0}, g_unknown{0};

uint32_t LoadBE(const uint8_t* p) {
  return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
}

// Rebuilds and hands over every shader the recipe derives from `ucode` (guest byte order).
void GiveShaders(rex::system::IGraphicsSystem* graphics, const uint8_t* ucode, uint32_t dwords,
                 uint64_t source_hash) {
  const PrepShader key{source_hash};
  auto [first, last] = std::equal_range(
      std::begin(kPrepShaders), std::end(kPrepShaders), key,
      [](const PrepShader& a, const PrepShader& b) { return a.source_hash < b.source_hash; });
  if (first == last) {
    ++g_unknown;
    return;
  }
  std::vector<uint8_t> words(ucode, ucode + size_t(dwords) * 4);
  for (auto it = first; it != last; ++it) {
    if (it->dword_count != dwords) {
      ++g_mismatched;
      continue;
    }
    std::memcpy(words.data(), ucode, words.size());
    for (uint32_t i = 0; i < it->patch_count; ++i) {
      const PrepPatch& patch = kPrepPatches[it->patch_first + i];
      uint8_t* w = words.data() + size_t(patch.word) * 4;
      w[0] = uint8_t(patch.value >> 24);
      w[1] = uint8_t(patch.value >> 16);
      w[2] = uint8_t(patch.value >> 8);
      w[3] = uint8_t(patch.value);
    }
    if (XXH3_64bits(words.data(), words.size()) != it->hash) {
      ++g_mismatched;  // another game version: this one builds at its first draw
      continue;
    }
    graphics->PrepareGuestShader(it->type, reinterpret_cast<const uint32_t*>(words.data()),
                                 dwords);
    ++g_given;
  }
}

void GiveExeShaders(rex::system::IGraphicsSystem* graphics, uint8_t* base) {
  for (const PrepShader& s : kPrepShaders) {
    if (!s.exe_address) {
      continue;
    }
    const uint8_t* ucode = base + s.exe_address;
    if (XXH3_64bits(ucode, size_t(s.dword_count) * 4) == s.source_hash) {
      GiveShaders(graphics, ucode, s.dword_count, s.source_hash);
    }
  }
}

void DumpContainer(uint8_t* base, uint32_t container, const std::string& path) {
  if (container < 0x10000 || container >= 0xF0000000u - 0x4000) {
    return;
  }
  static std::mutex lock;
  std::lock_guard<std::mutex> guard(lock);
  if (FILE* f = rex::filesystem::OpenFile(rex::to_path(path), "ab")) {
    const uint32_t header[4] = {container, 0x4000, 0, 0};
    std::fwrite(header, 4, 4, f);
    std::fwrite(base + container, 1, 0x4000, f);
    std::fclose(f);
  }
}

}  // namespace

// sub_8237D0E8: D3D's create-shader from a compiled container (r3), the new shader to *r4. The
// container: BE words, [0] 0x102A1100 | is-vertex, [1] offset of the program block, [6] offset of
// two words: microcode offset inside the program block and its size in bytes.
REX_HOOK_RAW(sub_8237D0E8) {
  const uint32_t container = ctx.r3.u32;
  __imp__sub_8237D0E8(ctx, base);

  const std::string dump = REXCVAR_GET(ts3_shader_probe_dump);
  if (!dump.empty()) {
    DumpContainer(base, container, dump);
  }
  rex::system::IGraphicsSystem* graphics = g_graphics.load(std::memory_order_acquire);
  if (!graphics || container < 0x10000 || container >= 0xF0000000u) {
    return;
  }
  const uint8_t* c = base + container;
  const uint32_t magic = LoadBE(c);
  if ((magic & ~1u) != kContainerMagic) {
    return;
  }
  const uint32_t program = LoadBE(c + 4);
  const uint32_t info = LoadBE(c + 24);
  if (!info || info > 0x100000 || program > 0x100000) {
    return;
  }
  const uint32_t offset = LoadBE(c + info);
  const uint32_t size = LoadBE(c + info + 4);
  if (!size || size % 4 || size > 0x40000 || offset > 0x100000) {
    return;
  }
  const uint8_t* ucode = c + program + offset;
  GiveShaders(graphics, ucode, size / 4, XXH3_64bits(ucode, size));
}

namespace ts3 {

void PreparePipelineRecipe(rex::Runtime* runtime, const std::filesystem::path& cache_root) {
  if (!REXCVAR_GET(ts3_prepare_shaders) || !runtime || cache_root.empty()) {
    return;
  }
  g_graphics.store(runtime->graphics_system(), std::memory_order_release);
  // D3D's own shaders are in the exe image, already in memory: the first frames use them.
  if (runtime->graphics_system() && runtime->virtual_membase()) {
    GiveExeShaders(runtime->graphics_system(), runtime->virtual_membase());
  }

  // Add the recipe's pipelines the cache file doesn't have. Only the fragment shader interlock
  // render path (the default) has a recipe; another path's file is left alone.
  const auto dir = cache_root / "shaders" / "shareable";
  std::error_code ec;
  std::filesystem::create_directories(dir, ec);
  const auto path = dir / "545407FF.fsi.vk.xpso";
  std::vector<uint8_t> data;
  if (FILE* f = rex::filesystem::OpenFile(path, "rb")) {
    data.resize(size_t(std::filesystem::file_size(path, ec)));
    data.resize(std::fread(data.data(), 1, data.size(), f));
    std::fclose(f);
  }
  const size_t header_size = sizeof(kPrepXpsoHeader);
  if (!data.empty() &&
      (data.size() < header_size || std::memcmp(data.data(), kPrepXpsoHeader, header_size))) {
    REXLOG_WARN("ts3: pipeline recipe skipped: the cache file is another storage version");
    return;
  }
  std::set<uint64_t> present;
  size_t end = header_size;
  for (; end + kPipelineRecordSize <= data.size(); end += kPipelineRecordSize) {
    uint64_t hash;
    std::memcpy(&hash, data.data() + end, 8);
    present.insert(hash);
  }
  if (!data.empty() && end != data.size()) {
    std::filesystem::resize_file(path, end, ec);  // a cut-off last record
  }
  FILE* f = rex::filesystem::OpenFile(path, "ab");
  if (!f) {
    return;
  }
  if (data.empty()) {
    std::fwrite(kPrepXpsoHeader, 1, header_size, f);
  }
  size_t added = 0;
  for (size_t i = 0; i < kPrepPipelineCount; ++i) {
    const uint8_t* r = kPrepPipelines + i * kPipelineRecordSize;
    uint64_t hash;
    std::memcpy(&hash, r, 8);
    if (!present.count(hash)) {
      std::fwrite(r, 1, kPipelineRecordSize, f);
      ++added;
    }
  }
  std::fclose(f);
  REXLOG_INFO("ts3: shader recipe: {} shaders, {} pipelines ({} added to the cache file)",
              std::size(kPrepShaders), kPrepPipelineCount, added);
}

}  // namespace ts3
