// topspin3 - setup: where the game is, the player's settings file, and the disc check.
//
// The setup window (topspin3_install) checks the player's disc image with CheckGame and extracts it
// into game\ next to the installed exe. The settings go to topspin3.user.toml next to the exe.
// Releases would ship topspin3.toml only, so a new version unpacked over an old one keeps the player's file.
// Based on FIFA Street 3's launcher; the difference: other discs are refused, not just warned
// about, as config/supported-discs.json says ("Other images are refused until checked").

#include "topspin3_launcher.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <span>
#include <vector>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/filesystem/devices/disc_image_device.h>
#include <rex/filesystem/entry.h>
#include <rex/filesystem/file.h>
#include <rex/input/active_device.h>
#include <rex/logging.h>
#include <rex/system/xtypes.h>

#include "../third_party/rexglue-sdk/thirdparty/crypto/TinySHA1.hpp"

namespace ts3 {

namespace {

// The supported disc (config/supported-discs.json): default.xex size and SHA-1. Keep in step.
constexpr uint64_t kXexSize = 4587520;
constexpr const char* kXexSha1 = "8CE027F325A8A2474783D09C7318456D2217A52D";
constexpr uint32_t kTitleId = 0x545407FF;

std::string Sha1Hex(std::span<const uint8_t> data) {
  sha1::SHA1 sha;
  sha.processBytes(data.data(), data.size());
  uint8_t digest[20];
  sha.finalize(digest);
  std::string hex;
  for (uint8_t b : digest) {
    hex += fmt::format("{:02X}", b);
  }
  return hex;
}

uint32_t ReadBe32(const std::vector<uint8_t>& d, size_t at) {
  return at + 4 <= d.size() ? uint32_t(d[at]) << 24 | uint32_t(d[at + 1]) << 16 |
                                  uint32_t(d[at + 2]) << 8 | uint32_t(d[at + 3])
                            : 0;
}

// Title ID and version from the XEX2 execution info header (key 0x00040006); 0 if absent.
void ReadExecutionInfo(const std::vector<uint8_t>& xex, uint32_t& title_id, uint32_t& version) {
  title_id = version = 0;
  const uint32_t count = ReadBe32(xex, 0x14);
  for (uint32_t i = 0; i < count && i < 64; ++i) {
    const size_t entry = 0x18 + size_t(i) * 8;
    if (ReadBe32(xex, entry) == 0x00040006) {
      const size_t info = ReadBe32(xex, entry + 4);
      version = ReadBe32(xex, info + 4);
      title_id = ReadBe32(xex, info + 12);
      return;
    }
  }
}

rex::ui::LauncherDialog::GameCheck CheckXex(const std::vector<uint8_t>& xex) {
  if (xex.size() < 4 || std::memcmp(xex.data(), "XEX2", 4) != 0) {
    return {false, "This has no Xbox 360 game executable (default.xex)."};
  }
  const std::string sha1 = Sha1Hex(xex);
  if (xex.size() == kXexSize && sha1 == kXexSha1) {
    return {true, "Ready: Top Spin 3 (USA, Europe) version 0.0.0.1, the version this port was made from."};
  }
  uint32_t title_id, version;
  ReadExecutionInfo(xex, title_id, version);
  // Logged so a report says which disc it was.
  REXLOG_WARN("Game check: unsupported disc: title {:08X}, version {:08X}, default.xex {} bytes, "
              "SHA-1 {}",
              title_id, version, xex.size(), sha1);
  if (title_id != kTitleId) {
    return {false, fmt::format("This isn't Top Spin 3 (title {:08X}). It can't be installed. Select "
                               "your Top Spin 3 disc image or game folder.",
                               title_id)};
  }
  // Xbox 360 version words: major 4 bits, minor 4, build 16, revision 8.
  return {false, fmt::format("This isn't Top Spin 3 version 0.0.0.1 (USA, Europe), the version this port "
                             "was made from (this one is {}.{}.{}.{}). It can't be installed: the port's "
                             "code is made from that one version's program.",
                             version >> 28, (version >> 24) & 15, (version >> 8) & 0xFFFF, version & 0xFF)};
}

}  // namespace

std::filesystem::path WritableFolder() {
  const auto exe_dir = rex::filesystem::GetExecutableFolder();
#ifdef _WIN32
  return exe_dir;
#else
  // Linux: beside the program may be an unpacked AppImage's usr/bin (replaced by every update) or a
  // mounted one (read only), so the player's settings and the logs go where the saves go: RecompLauncher's
  // data folder, else the portable folder (portable.txt beside the program), else ~/.local/share/topspin3.
  if (auto data = RecompLauncherData(); !data.empty()) return data;
  std::error_code ec;
  if (std::filesystem::exists(exe_dir / "portable.txt", ec)) return exe_dir;
  return rex::filesystem::GetUserFolder() / "topspin3";
#endif
}

std::filesystem::path UserSettingsPath() {
  return WritableFolder() / "topspin3.user.toml";
}

void PlaceLinuxLogs() {
#ifndef _WIN32
  const auto dir = WritableFolder();
  if (dir == rex::filesystem::GetExecutableFolder() || !rex::cvar::Query<std::string>("log_file").empty()) {
    return;  // portable: the SDK's logs/ beside the program
  }
  std::error_code ec;
  std::filesystem::create_directories(dir / "logs", ec);
  rex::cvar::SetFlagFromCommandLine("log_file", rex::path_to_utf8(dir / "logs" / "topspin3.log"));
#endif
}

bool IsScriptedRun() { return !rex::cvar::Query<std::string>("input_script").empty(); }

bool UnderRecompLauncher() {
  const char* v = std::getenv("RECOMPLAUNCHER");
  return v && *v && std::strcmp(v, "0") != 0;
}

std::filesystem::path RecompLauncherData() {
#ifdef _WIN32
  const wchar_t* v = _wgetenv(L"RECOMPLAUNCHER_DATA");  // the wide form: any folder name
  return v && *v ? std::filesystem::path(v) : std::filesystem::path();
#else
  const char* v = std::getenv("RECOMPLAUNCHER_DATA");
  return v && *v ? std::filesystem::u8path(v) : std::filesystem::path();
#endif
}

void ApplyRecompLauncherMode() {
  const char* mode = std::getenv("RECOMPLAUNCHER_MODE");
  if (mode && std::strcmp(mode, "bigpicture") == 0 &&
      rex::cvar::GetFlagSource("fullscreen") != rex::cvar::Source::kCommandLine) {
    rex::cvar::SetFlagFromCommandLine("fullscreen", "true");
  }
}

void ApplyRecompLauncherPad() {
  if (!UnderRecompLauncher()) {
    return;
  }
  const char* mode = std::getenv("RECOMPLAUNCHER_MODE");
  const char* pad = std::getenv("RECOMPLAUNCHER_PAD");
  REXLOG_INFO("RecompLauncher: data {}, mode {}, pad {}", rex::path_to_utf8(RecompLauncherData()),
              mode ? mode : "-", pad ? pad : "-");
  if (!pad || rex::cvar::Query<std::string>("ts3_key_prompts") != "auto" ||
      rex::cvar::Query<std::string>("input_prompts") != "auto") {
    return;
  }
  if (std::strcmp(pad, "playstation") == 0) {
    rex::input::NoteInputUsed(rex::input::InputFamily::kPlayStation);
  } else if (std::strcmp(pad, "xbox") == 0) {
    rex::input::NoteInputUsed(rex::input::InputFamily::kXbox);
  }
}

std::filesystem::path FindGame(const std::filesystem::path& exe_dir) {
  // 1. The command line or the player's settings file.
  std::filesystem::path configured = rex::cvar::Query<std::string>("game_data_root");
  if (!configured.empty()) {
    return configured.is_relative() ? exe_dir / configured : configured;
  }
  std::error_code ec;
  // 2. An extracted game folder next to the exe.
  if (std::filesystem::is_regular_file(exe_dir / "game" / "default.xex", ec)) {
    return exe_dir / "game";
  }
  // 3. A disc image next to the exe (the first one in name order).
  std::vector<std::filesystem::path> isos;
  for (const auto& entry : std::filesystem::directory_iterator(exe_dir, ec)) {
    auto ext = entry.path().extension().string();
    for (auto& c : ext) c = char(std::tolower(static_cast<unsigned char>(c)));
    if (ext == ".iso" && entry.is_regular_file(ec)) {
      isos.push_back(entry.path());
    }
  }
  std::sort(isos.begin(), isos.end());
  return isos.empty() ? std::filesystem::path() : isos.front();
}

std::vector<uint8_t> ReadGameXex(const std::filesystem::path& path, std::string* error) {
  std::error_code ec;
  std::vector<uint8_t> xex;
  if (path.empty() || !std::filesystem::exists(path, ec)) {
    *error = "The game can't be found. Select your Top Spin 3 disc image (.iso) or extracted game folder.";
    return {};
  }
  if (std::filesystem::is_directory(path, ec)) {
    const auto xex_path = path / "default.xex";
    FILE* f = rex::filesystem::OpenFile(xex_path, "rb");
    if (!f) {
      *error = "This folder has no default.xex. Select the folder the game was extracted to, or the disc image.";
      return {};
    }
    xex.resize(size_t(std::filesystem::file_size(xex_path, ec)));
    xex.resize(std::fread(xex.data(), 1, xex.size(), f));
    std::fclose(f);
    return xex;
  }
  rex::filesystem::DiscImageDevice device("\\Device\\LauncherCheck", path);
  if (!device.Initialize()) {
    *error = "This file isn't an Xbox 360 game disc image.";
    return {};
  }
  rex::filesystem::Entry* entry = device.ResolvePath("default.xex");
  if (!entry) {
    *error = "This disc image has no Xbox 360 game executable.";
    return {};
  }
  rex::filesystem::File* file = nullptr;
  if (XFAILED(entry->Open(0x80000000 /* GENERIC_READ */, &file)) || !file) {
    *error = "This disc image couldn't be read.";
    return {};
  }
  xex.resize(entry->size());
  size_t read = 0;
  const bool ok = !XFAILED(file->ReadSync(std::span<uint8_t>(xex), 0, &read)) && read == xex.size();
  file->Destroy();
  if (!ok) {
    *error = "This disc image couldn't be read.";
    return {};
  }
  return xex;
}

rex::ui::LauncherDialog::GameCheck CheckGame(const std::filesystem::path& path) {
  std::string error;
  const std::vector<uint8_t> xex = ReadGameXex(path, &error);
  if (xex.empty()) {
    return {false, error.empty() ? std::string("The game's program couldn't be read.") : error};
  }
  return CheckXex(xex);
}

}  // namespace ts3
