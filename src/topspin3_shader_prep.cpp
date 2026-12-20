// topspin3 - every shader and pipeline built before the game first draws with it.
//
// Top Spin 3 keeps almost all of its shaders precompiled in its .arc archives (D3D containers) and
// compiles a few from HLSL while it runs. Each one reaches D3D through sub_8237D0E8 (D3D's
// create-shader), at boot and while a match loads. A new player's shader cache is empty, so
// without help each shader is translated and its pipeline built at its first draw: 75 builds and
// 18 held-back frames from boot to the first point of a match (NOTES 16, run cold2).
//
// tools/make_shader_prep.py turns test runs into topspin3_shader_prep.inc: for each shader, where
// its container is in the game files (or in default.xex), the vertex fetch words D3D rewrites in
// it before the GPU sees it, and the hashes; and the pipeline descriptions (render states and
// shader hashes) recorded on scripted tours. No microcode.
//
// Before the game starts (PrepareShaders) the missing shaders are rebuilt from the player's own
// files into the cache, each checked against its hash, and the pipelines added: the SDK then
// builds them all at load. The hook below covers the rest: shaders the game compiles while it
// runs, and any other version's files. It hands each new shader to the GPU code, which builds the
// stored pipelines that use it in the background, before their first draw.
//
// Nothing the game sees changes: the hook's original runs first, untouched.

#include "topspin3_shader_prep.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <span>
#include <set>
#include <string>
#include <vector>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/interfaces/graphics.h>

#define XXH_INLINE_ALL
#include <xxhash.h>

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#endif
#include <stb_image.h>  // its zlib decoder: the archives' blocks are zlib streams
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include <rex/filesystem/entry.h>
#include <rex/filesystem/file.h>
#include <rex/filesystem/vfs.h>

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
  int32_t archive;       // kPrepArchives index, -1: compiled by the game while it runs
  uint32_t block;        // offset of the PAM block in the archive
  uint32_t offset;       // offset of the container in the block's data
  uint32_t patch_first;
  uint32_t patch_count;
};
struct PrepPatch {
  uint32_t word;
  uint32_t value;
};

#include "topspin3_shader_prep.inc"
#include "topspin3_shader_prep_host.inc"  // the host render-target path (AMD, the Steam Deck)

constexpr size_t kPipelineRecordSize = 68;  // description hash + PipelineDescription, as recorded (MSVC)
// This build's own record: the Itanium C++ ABI (Clang / GCC on Linux) packs the description's 45 bits of
// render-state flags into 6 bytes where MSVC uses two 4-byte units, so there the description is 58 bytes,
// not 60. The recipe (recorded on Windows) is converted on writing: the 2 padding bytes after byte 42 of
// the description go and the hash is recomputed (checked: all 128 host pipelines a native Steam Deck run
// recorded equal the converted Proton records, NOTES 40).
#ifdef _WIN32
constexpr size_t kLocalPipelineRecordSize = kPipelineRecordSize;
#else
constexpr size_t kLocalPipelineRecordSize = 66;
#endif
constexpr uint32_t kContainerMagic = 0x102A1100;

std::atomic<rex::system::IGraphicsSystem*> g_graphics{nullptr};
std::atomic<uint32_t> g_given{0}, g_mismatched{0}, g_unknown{0};

uint32_t LoadBE(const uint8_t* p) {
  return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
}

// Container layout: BE words, [0] 0x102A1100 | is-vertex, [1] offset of the program block, [6]
// offset of two words: microcode offset inside the program block and its size in bytes.
// Returns the microcode or an empty span.
std::span<const uint8_t> ContainerMicrocode(const uint8_t* c, size_t available) {
  if (available < 32 || (LoadBE(c) & ~1u) != kContainerMagic) {
    return {};
  }
  const uint32_t program = LoadBE(c + 4);
  const uint32_t info = LoadBE(c + 24);
  if (!info || size_t(info) + 8 > available || program > available) {
    return {};
  }
  const uint32_t offset = LoadBE(c + info);
  const uint32_t size = LoadBE(c + info + 4);
  if (!size || size % 4 || size_t(program) + offset + size > available) {
    return {};
  }
  return {c + program + offset, size};
}

// Applies a recipe entry's rewritten words to `ucode` (a copy of the source) and checks the hash.
bool BuildShader(const PrepShader& s, std::span<const uint8_t> source, std::vector<uint8_t>& out) {
  if (source.size() != size_t(s.dword_count) * 4) {
    return false;
  }
  out.assign(source.begin(), source.end());
  for (uint32_t i = 0; i < s.patch_count; ++i) {
    const PrepPatch& patch = kPrepPatches[s.patch_first + i];
    uint8_t* w = out.data() + size_t(patch.word) * 4;
    w[0] = uint8_t(patch.value >> 24);
    w[1] = uint8_t(patch.value >> 16);
    w[2] = uint8_t(patch.value >> 8);
    w[3] = uint8_t(patch.value);
  }
  return XXH3_64bits(out.data(), out.size()) == s.hash;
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
  std::vector<uint8_t> words;
  for (auto it = first; it != last; ++it) {
    if (!BuildShader(*it, {ucode, size_t(dwords) * 4}, words)) {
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

// sub_8237D0E8: D3D's create-shader from a compiled container (r3), the new shader to *r4.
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
  const auto ucode = ContainerMicrocode(base + container, 0x40000);
  if (!ucode.empty()) {
    GiveShaders(graphics, ucode.data(), uint32_t(ucode.size() / 4),
                XXH3_64bits(ucode.data(), ucode.size()));
  }
}

namespace {

// Reads `size` bytes at `offset` of a game file.
bool ReadAt(rex::filesystem::File* file, uint64_t offset, size_t size, std::vector<uint8_t>& out) {
  out.resize(size);
  size_t read = 0;
  if (XFAILED(file->ReadSync(std::span<uint8_t>(out), offset, &read))) {
    return false;
  }
  out.resize(read);
  return true;
}

// One stored file of a PAM archive: 'PAM-ZLB\0' (zlib) or 'PAM-NIL\0' (stored), then BE words:
// chunk count n, chunk size, last chunk size, total size, 3 words, header size (from the magic,
// 40 + 4 * (2n - 1)), n - 1 chunk end offsets (from the magic), n words. Each chunk is its own zlib
// stream.
bool ReadPamBlock(rex::filesystem::File* file, uint64_t z, uint64_t file_size,
                  std::vector<uint8_t>& out) {
  std::vector<uint8_t> head;
  if (!ReadAt(file, z, 40, head) || head.size() < 40) {
    return false;
  }
  const bool zlib = !std::memcmp(head.data(), "PAM-ZLB", 8);
  if (!zlib && std::memcmp(head.data(), "PAM-NIL", 8)) {
    return false;
  }
  const uint32_t n = LoadBE(&head[8]), chunk = LoadBE(&head[12]), last = LoadBE(&head[16]);
  const uint32_t total = LoadBE(&head[20]), header = LoadBE(&head[36]);
  if (!n || n > 4096 || !total || total > 256u << 20 || header != 40 + 4 * (2 * n - 1)) {
    return false;
  }
  if (!zlib) {
    return ReadAt(file, z + header, total, out) && out.size() == total;
  }
  std::vector<uint8_t> ends;
  if (!ReadAt(file, z + 40, size_t(n - 1) * 4, ends)) {
    return false;
  }
  out.resize(total);
  size_t produced = 0;
  std::vector<uint8_t> packed;
  for (uint32_t i = 0; i < n; ++i) {
    const uint64_t start = z + (i ? LoadBE(&ends[size_t(i - 1) * 4]) : header);
    const uint64_t end = i + 1 < n ? z + LoadBE(&ends[size_t(i) * 4])
                                   : std::min<uint64_t>(start + chunk + 4096, file_size);
    const size_t want = i + 1 < n ? chunk : last;
    if (end <= start || produced + want > out.size() || !ReadAt(file, start, end - start, packed)) {
      return false;
    }
    const int got = stbi_zlib_decode_buffer(reinterpret_cast<char*>(out.data() + produced),
                                            int(want), reinterpret_cast<const char*>(packed.data()),
                                            int(packed.size()));
    if (got != int(want)) {
      return false;
    }
    produced += want;
  }
  return produced == total;
}

FILE* OpenForAppend(const std::filesystem::path& path, std::span<const uint8_t> header,
                    std::vector<uint8_t>& records, size_t (*record_size)(std::span<const uint8_t>)) {
  std::vector<uint8_t> data;
  std::error_code ec;
  if (FILE* f = rex::filesystem::OpenFile(path, "rb")) {
    data.resize(size_t(std::filesystem::file_size(path, ec)));
    data.resize(std::fread(data.data(), 1, data.size(), f));
    std::fclose(f);
  }
  records.clear();
  if (!data.empty()) {
    if (data.size() < header.size() || std::memcmp(data.data(), header.data(), header.size())) {
      return nullptr;  // another storage version: the SDK starts it over
    }
    size_t p = header.size();
    while (p < data.size()) {
      const size_t n = record_size(std::span<const uint8_t>(data).subspan(p));
      if (!n || p + n > data.size()) {
        break;
      }
      p += n;
    }
    records.assign(data.begin() + header.size(), data.begin() + p);
    if (p != data.size()) {
      std::filesystem::resize_file(path, p, ec);  // a cut-off last record
      if (ec) {
        return nullptr;
      }
    }
  }
  FILE* f = rex::filesystem::OpenFile(path, "ab");
  if (f && data.empty()) {
    std::fwrite(header.data(), 1, header.size(), f);
  }
  return f;
}

size_t ShaderRecordSize(std::span<const uint8_t> d) {
  if (d.size() < 12) {
    return 0;
  }
  uint32_t word;
  std::memcpy(&word, d.data() + 8, 4);
  return 12 + size_t(word & 0x7FFFFFFF) * 4;
}

size_t PipelineRecordSize(std::span<const uint8_t> d) {
  return d.size() >= kLocalPipelineRecordSize ? kLocalPipelineRecordSize : 0;
}

}  // namespace

namespace ts3 {

void PrepareShaders(rex::Runtime* runtime, const std::filesystem::path& cache_root) {
  if (!REXCVAR_GET(ts3_prepare_shaders) || !runtime || cache_root.empty()) {
    return;
  }
  const auto start = std::chrono::steady_clock::now();
  rex::system::IGraphicsSystem* graphics = runtime->graphics_system();
  g_graphics.store(graphics, std::memory_order_release);
  const auto dir = cache_root / "shaders" / "shareable";
  std::error_code ec;
  std::filesystem::create_directories(dir, ec);

  // Shaders: the missing ones, rebuilt from the player's files.
  std::vector<uint8_t> records;
  FILE* xsh = OpenForAppend(dir / "545407FF.xsh", kPrepXshHeader, records, ShaderRecordSize);
  if (!xsh) {
    REXLOG_WARN("ts3: shader preparation skipped (the shader cache file can't be used)");
    return;
  }
  std::set<uint64_t> have;
  for (size_t p = 0; p < records.size(); p += ShaderRecordSize(std::span<const uint8_t>(records).subspan(p))) {
    uint64_t hash;
    std::memcpy(&hash, records.data() + p, 8);
    have.insert(hash);
  }
  size_t added = 0, failed = 0;
  std::vector<uint8_t> built;
  auto add = [&](const PrepShader& s, std::span<const uint8_t> source) {
    if (!BuildShader(s, source, built)) {
      ++failed;  // another game version: this one comes from the hook or its first draw
      return;
    }
    const uint32_t word = s.dword_count | (s.type << 31);
    std::fwrite(&s.hash, 8, 1, xsh);
    std::fwrite(&word, 4, 1, xsh);
    std::fwrite(built.data(), 1, built.size(), xsh);
    have.insert(s.hash);
    ++added;
  };
  // Missing shaders by archive and block, so each block is read and unpacked once.
  std::map<std::pair<int32_t, uint32_t>, std::vector<const PrepShader*>> wanted;
  for (const PrepShader& s : kPrepShaders) {
    if (have.count(s.hash)) {
      continue;
    }
    if (s.exe_address) {
      // D3D's own shaders: in the exe image, already in memory.
      if (uint8_t* base = runtime->virtual_membase()) {
        add(s, {base + s.exe_address, size_t(s.dword_count) * 4});
      }
    } else if (s.archive >= 0) {
      wanted[{s.archive, s.block}].push_back(&s);
    }
  }
  auto* vfs = runtime->file_system();
  std::vector<uint8_t> data;
  int32_t open_archive = -1;
  rex::filesystem::File* file = nullptr;
  uint64_t file_size = 0;
  for (const auto& [key, shaders] : wanted) {
    if (key.first != open_archive) {
      if (file) {
        file->Destroy();
        file = nullptr;
      }
      open_archive = key.first;
      rex::filesystem::Entry* entry = vfs ? vfs->ResolvePath(kPrepArchives[key.first]) : nullptr;
      if (!entry || XFAILED(entry->Open(0x80000000 /* generic read */, &file))) {
        file = nullptr;
      }
      file_size = entry ? entry->size() : 0;
    }
    if (!file || !ReadPamBlock(file, key.second, file_size, data)) {
      failed += shaders.size();
      continue;
    }
    for (const PrepShader* s : shaders) {
      if (have.count(s->hash)) {
        continue;
      }
      const auto ucode = s->offset < data.size()
                             ? ContainerMicrocode(data.data() + s->offset, data.size() - s->offset)
                             : std::span<const uint8_t>();
      if (ucode.empty() || XXH3_64bits(ucode.data(), ucode.size()) != s->source_hash) {
        ++failed;
        continue;
      }
      add(*s, ucode);
    }
  }
  if (file) {
    file->Destroy();
  }
  std::fclose(xsh);

  // Pipelines: every recorded one the cache file doesn't have. Ones whose shaders the game
  // compiles while it runs wait in the SDK until the hook hands those over.
  size_t added_pipelines = 0;
  // Each render-target path keeps its own file (fsi / fbo); both get theirs, so a switch of path (PC
  // SETTINGS, an AMD GPU with vulkan_fsi_amd_host) finds its pipelines ready too.
  auto add_pipelines = [&](const char* file, std::span<const uint8_t> header, const uint8_t* recipe,
                           size_t count) {
    FILE* f = OpenForAppend(dir / file, header, records, PipelineRecordSize);
    if (!f) {
      REXLOG_WARN("ts3: pipeline recipe for {} skipped: the cache file is another storage version", file);
      return;
    }
    std::set<uint64_t> present;
    for (size_t p = 0; p + kLocalPipelineRecordSize <= records.size(); p += kLocalPipelineRecordSize) {
      uint64_t hash;
      std::memcpy(&hash, records.data() + p, 8);
      present.insert(hash);
    }
    for (size_t i = 0; i < count; ++i) {
      const uint8_t* r = recipe + i * kPipelineRecordSize;
      uint8_t local[kPipelineRecordSize];
      if constexpr (kLocalPipelineRecordSize == kPipelineRecordSize) {
        std::memcpy(local, r, kPipelineRecordSize);
      } else {
        std::memcpy(local + 8, r + 8, 42);
        std::memcpy(local + 8 + 42, r + 8 + 44, kPipelineRecordSize - 8 - 44);
        const uint64_t local_hash = XXH3_64bits(local + 8, kLocalPipelineRecordSize - 8);
        std::memcpy(local, &local_hash, 8);
      }
      uint64_t hash;
      std::memcpy(&hash, local, 8);
      if (!present.count(hash)) {
        std::fwrite(local, 1, kLocalPipelineRecordSize, f);
        ++added_pipelines;
      }
    }
    std::fclose(f);
  };
  add_pipelines("545407FF.fsi.vk.xpso", kPrepXpsoHeader, kPrepPipelines, kPrepPipelineCount);
  add_pipelines("545407FF.fbo.vk.xpso", kPrepHostXpsoHeader, kPrepHostPipelines, kPrepHostPipelineCount);
  const double ms =
      std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
  REXLOG_INFO("ts3: shader preparation: {} shaders and {} pipelines added from the game files "
              "({} not matching this game version), recipe {} shaders / {} + {} host pipelines, {:.0f} ms",
              added, added_pipelines, failed, std::size(kPrepShaders), kPrepPipelineCount,
              kPrepHostPipelineCount, ms);
}
namespace {

std::filesystem::path SetupMarker(const std::filesystem::path& cache_root) {
  return cache_root / "shaders" / "topspin3_prepared.txt";
}

std::string RecipeId() {
  return fmt::format("recipe {} shaders {} pipelines {:016x} host {} {:016x}\n", std::size(kPrepShaders),
                     kPrepPipelineCount,
                     XXH3_64bits(kPrepPipelines, kPrepPipelineCount * kPipelineRecordSize),
                     kPrepHostPipelineCount,
                     XXH3_64bits(kPrepHostPipelines, kPrepHostPipelineCount * kPipelineRecordSize));
}

}  // namespace

bool ShadersPrepared(const std::filesystem::path& cache_root) {
  std::string text(256, '\0');
  FILE* f = rex::filesystem::OpenFile(SetupMarker(cache_root), "rb");
  if (!f) {
    return false;
  }
  text.resize(std::fread(text.data(), 1, text.size(), f));
  std::fclose(f);
  return text == RecipeId();
}

bool ReadArchiveBlock(rex::Runtime* runtime, const char* path, uint64_t offset, std::vector<uint8_t>& out) {
  auto* vfs = runtime ? runtime->file_system() : nullptr;
  rex::filesystem::Entry* entry = vfs ? vfs->ResolvePath(path) : nullptr;
  rex::filesystem::File* file = nullptr;
  if (!entry || XFAILED(entry->Open(0x80000000 /* generic read */, &file)) || !file) {
    return false;
  }
  const bool ok = ReadPamBlock(file, offset, entry->size(), out);
  file->Destroy();
  return ok;
}

void MarkShadersPrepared(const std::filesystem::path& cache_root) {
  std::error_code ec;
  std::filesystem::create_directories(SetupMarker(cache_root).parent_path(), ec);
  if (FILE* f = rex::filesystem::OpenFile(SetupMarker(cache_root), "wb")) {
    const std::string id = RecipeId();
    std::fwrite(id.data(), 1, id.size(), f);
    std::fclose(f);
  }
}

}  // namespace ts3
