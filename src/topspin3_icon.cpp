// topspin3 - the game's icon, made from the player's own default.xex (its title image).
//
// The port ships no game art. The disc's default.xex carries the title's dashboard image (a
// 64x64 PNG in its XDBF resource block); on the first start it is copied out of the player's own
// game, into their data folder, and shown as the window's and taskbar's icon from then on.

#include "topspin3_icon.h"

#include <cstdio>
#include <cstring>
#include <vector>

#include <SDL3/SDL.h>

#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/platform.h>
#include <rex/system/lzx.h>
#include <rex/ui/window_sdl.h>
#if REX_PLATFORM_WIN32
#include <rex/ui/native_setup.h>
#endif

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#endif
#include <stb_image.h>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// AES for the disc's default.xex (as the SDK's xex_module.cpp).
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#endif
#include "../third_party/rexglue-sdk/thirdparty/crypto/rijndael-alg-fst.c"
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

namespace ts3 {

namespace {

constexpr uint32_t kImageBase = 0x82000000;
constexpr uint32_t kImageSize = 0x00D30000;

uint32_t Be32(const uint8_t* p) {
  return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
}

// XDBF: 'XDBF', version, table size, used entries, free table size, used free entries; then
// entries {u16 namespace, u64 id, u32 offset, u32 size}, the free table (8 bytes each), the data.
std::vector<uint8_t> FindTitleImage(const uint8_t* image, size_t image_size = kImageSize) {
  for (size_t at = 0; at + 24 <= image_size; at += 4) {
    const uint8_t* d = image + at;
    if (std::memcmp(d, "XDBF", 4)) {
      continue;
    }
    const uint32_t table = Be32(d + 8), used = Be32(d + 12), free_table = Be32(d + 16);
    if (table > 4096 || used > table || free_table > 4096) {
      continue;
    }
    const size_t data_start = 24 + size_t(table) * 18 + size_t(free_table) * 8;
    for (uint32_t i = 0; i < used; ++i) {
      const uint8_t* e = d + 24 + size_t(i) * 18;
      const uint16_t ns = uint16_t(e[0] << 8 | e[1]);
      const uint64_t id = uint64_t(Be32(e + 2)) << 32 | Be32(e + 6);
      const uint32_t offset = Be32(e + 10), size = Be32(e + 14);
      if (ns == 2 && id == 0x8000 && size >= 8 && size < 1u << 20 &&
          at + data_start + offset + size <= image_size &&
          !std::memcmp(d + data_start + offset, "\x89PNG", 4)) {
        const uint8_t* png = d + data_start + offset;
        return {png, png + size};
      }
    }
  }
  return {};
}

bool WriteFile(const std::filesystem::path& path, const void* data, size_t size) {
  FILE* f = rex::filesystem::OpenFile(path, "wb");
  if (!f) {
    return false;
  }
  const bool ok = std::fwrite(data, 1, size, f) == size;
  std::fclose(f);
  return ok;
}

// The XEX2 image (decrypted with the retail key, unpacked): what the console loads at 0x82000000.
// Empty if this XEX is laid out in a way this doesn't read.
std::vector<uint8_t> XexImage(const std::vector<uint8_t>& xex) {
  static const uint8_t kRetailKey[16] = {0x20, 0xB1, 0x85, 0xA5, 0x9D, 0x28, 0xFD, 0xC3,
                                         0x40, 0x58, 0x3F, 0xBB, 0x08, 0x96, 0xBF, 0x91};
  if (xex.size() < 24 || std::memcmp(xex.data(), "XEX2", 4)) {
    return {};
  }
  const uint8_t* d = xex.data();
  const uint32_t header_size = Be32(d + 8), security = Be32(d + 16), count = Be32(d + 20);
  uint32_t format = 0;
  for (uint32_t i = 0; i < count && 24 + size_t(i) * 8 + 8 <= xex.size(); ++i) {
    if (Be32(d + 24 + i * 8) == 0x000003FF) {
      format = Be32(d + 24 + i * 8 + 4);
    }
  }
  if (!format || format + 8 > xex.size() || security + 0x160 > xex.size() || header_size >= xex.size()) {
    return {};
  }
  const uint32_t info_size = Be32(d + format);
  const uint16_t encryption = uint16_t(d[format + 4] << 8 | d[format + 5]);
  const uint16_t compression = uint16_t(d[format + 6] << 8 | d[format + 7]);
  const uint32_t image_size = Be32(d + security + 4);
  if (image_size == 0 || image_size > (64u << 20) || format + info_size > xex.size()) {
    return {};
  }
  std::vector<uint8_t> data(d + header_size, d + xex.size());
  if (encryption == 1) {
    uint32_t rk[4 * (MAXNR + 1)];
    uint8_t session[16];
    int nr = rijndaelKeySetupDec(rk, kRetailKey, 128);
    rijndaelDecrypt(rk, nr, d + security + 0x150, session);
    nr = rijndaelKeySetupDec(rk, session, 128);
    uint8_t iv[16] = {}, block[16];
    for (size_t at = 0; at + 16 <= data.size(); at += 16) {
      std::memcpy(block, &data[at], 16);
      rijndaelDecrypt(rk, nr, block, &data[at]);
      for (int i = 0; i < 16; ++i) {
        data[at + i] ^= iv[i];
      }
      std::memcpy(iv, block, 16);
    }
  } else if (encryption != 0) {
    return {};
  }
  std::vector<uint8_t> image(image_size, 0);
  if (compression == 1) {  // basic: (data, zeros) blocks
    size_t from = 0, to = 0;
    for (uint32_t at = format + 8; at + 8 <= format + info_size; at += 8) {
      const uint32_t size = Be32(d + at), zeros = Be32(d + at + 4);
      if (from + size > data.size() || to + size > image.size()) {
        return {};
      }
      std::memcpy(&image[to], &data[from], size);
      from += size;
      to += size + zeros;
    }
    return image;
  }
  if (compression != 2) {
    return {};
  }
  // normal: blocks of [next block size, next block hash, chunks of [size BE16, bytes]...], then LZX.
  const uint32_t window = Be32(d + format + 8);
  uint32_t block_size = Be32(d + format + 12);
  std::vector<uint8_t> packed;
  size_t at = 0;
  while (block_size && at + block_size <= data.size()) {
    const size_t next = at + block_size;
    const uint32_t next_size = Be32(&data[at]);
    size_t p = at + 24;
    while (p + 2 <= next) {
      const size_t chunk = size_t(data[p]) << 8 | data[p + 1];
      p += 2;
      if (!chunk || p + chunk > next) {
        break;
      }
      packed.insert(packed.end(), data.begin() + p, data.begin() + p + chunk);
      p += chunk;
    }
    at = next;
    block_size = next_size;
  }
  if (packed.empty() ||
      lzx_decompress(packed.data(), packed.size(), image.data(), image.size(), window, nullptr, 0) != 0) {
    return {};
  }
  return image;
}

}  // namespace

std::vector<uint8_t> TitleImageFromXex(const std::vector<uint8_t>& xex) {
  const std::vector<uint8_t> image = XexImage(xex);
  return image.empty() ? std::vector<uint8_t>() : FindTitleImage(image.data(), image.size());
}

std::filesystem::path IconPath(const std::filesystem::path& user_data_root, const char* extension) {
  return user_data_root / (std::string("topspin3_icon") + extension);
}

bool SaveGameIcon(const uint8_t* base, const std::filesystem::path& user_data_root) {
  std::error_code ec;
  const auto png_path = IconPath(user_data_root, ".png");
  const auto ico_path = IconPath(user_data_root, ".ico");
  if (!base || user_data_root.empty() ||
      (std::filesystem::exists(png_path, ec) && std::filesystem::exists(ico_path, ec))) {
    return false;
  }
  const std::vector<uint8_t> png = FindTitleImage(base + kImageBase);
  int w = 0, h = 0, n = 0;
  if (png.empty() || !stbi_info_from_memory(png.data(), int(png.size()), &w, &h, &n) || w < 16 ||
      h < 16 || w > 256 || h > 256) {
    REXLOG_WARN("ts3: no title image in the game's default.xex; the window keeps its own icon");
    return false;
  }
  std::filesystem::create_directories(user_data_root, ec);
  // .ico with the PNG inside (Windows Vista and later): one 6-byte header, one 16-byte entry.
  std::vector<uint8_t> ico(22);
  auto put16 = [&](size_t at, uint32_t v) { ico[at] = uint8_t(v), ico[at + 1] = uint8_t(v >> 8); };
  auto put32 = [&](size_t at, uint32_t v) { put16(at, v & 0xFFFF), put16(at + 2, v >> 16); };
  put16(2, 1);  // icon
  put16(4, 1);  // one image
  ico[6] = uint8_t(w == 256 ? 0 : w);
  ico[7] = uint8_t(h == 256 ? 0 : h);
  put16(10, 1);   // planes
  put16(12, 32);  // bits per pixel
  put32(14, uint32_t(png.size()));
  put32(18, 22);
  ico.insert(ico.end(), png.begin(), png.end());
  const bool ok = WriteFile(png_path, png.data(), png.size()) &&
                  WriteFile(ico_path, ico.data(), ico.size());
  REXLOG_INFO("ts3: game icon {} ({}x{}) from the player's default.xex", ok ? "saved" : "not saved",
              w, h);
  return ok;
}

namespace {
std::vector<uint8_t> ReadAll(const std::filesystem::path& path) {
  std::vector<uint8_t> data;
  if (FILE* f = rex::filesystem::OpenFile(path, "rb")) {
    data.resize(1u << 20);
    data.resize(std::fread(data.data(), 1, data.size(), f));
    std::fclose(f);
  }
  return data;
}
}  // namespace

bool WriteShortcutIcon(const std::filesystem::path& png_path, const std::filesystem::path& ico_path) {
  return WriteIconFromPng(ReadAll(png_path), ico_path);
}

bool WriteIconFromPng(const std::vector<uint8_t>& png, const std::filesystem::path& ico_path) {
#if REX_PLATFORM_WIN32
  int w = 0, h = 0, n = 0;
  stbi_uc* pixels =
      png.empty() ? nullptr : stbi_load_from_memory(png.data(), int(png.size()), &w, &h, &n, 4);
  if (!pixels) {
    return false;
  }
  const std::vector<uint8_t> rgba(pixels, pixels + size_t(w) * h * 4);
  stbi_image_free(pixels);
  const bool ok = rex::ui::setup::WriteIcon(rgba, w, h, ico_path);
  REXLOG_INFO("ts3: shortcut icon {} ({}x{} title image)", ok ? "made" : "not made", w, h);
  return ok;
#else
  (void)png;
  (void)ico_path;
  return false;
#endif
}

void ApplyGameIcon(rex::ui::Window* window, const std::filesystem::path& user_data_root) {
  auto* sdl = dynamic_cast<rex::ui::WindowSDL*>(window);
  if (!sdl || !sdl->sdl_window() || user_data_root.empty()) {
    return;
  }
  const auto path = IconPath(user_data_root, ".png");
  std::vector<uint8_t> png;
  if (FILE* f = rex::filesystem::OpenFile(path, "rb")) {
    png.resize(1u << 20);
    png.resize(std::fread(png.data(), 1, png.size(), f));
    std::fclose(f);
  }
  int w = 0, h = 0, n = 0;
  stbi_uc* pixels =
      png.empty() ? nullptr : stbi_load_from_memory(png.data(), int(png.size()), &w, &h, &n, 4);
  if (!pixels) {
    return;
  }
  if (SDL_Surface* surface = SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_RGBA32, pixels, w * 4)) {
    SDL_SetWindowIcon(sdl->sdl_window(), surface);  // copies the pixels
    SDL_DestroySurface(surface);
  }
  stbi_image_free(pixels);
}

}  // namespace ts3
