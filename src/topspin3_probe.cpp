// topspin3 - research probe: how often candidate functions run, to find the game's per-frame
// time step (frame-rate work, PLAN 4). Off unless ts3_probe_calls is set; the hooks only count.

#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/interfaces/graphics.h>
#include <rex/ui/presenter.h>

#include "generated/default/topspin3_init.h"

REXCVAR_DEFINE_BOOL(ts3_probe_calls, false, "Top Spin 3",
                    "Research: log how many times a few candidate functions run per second "
                    "(the frame-rate work)")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);

REXCVAR_DEFINE_BOOL(ts3_feet_log, false, "Top Spin 3",
                    "Research: every 2 s, how low each player's root and lowest bone went (players sinking into "
                    "the court, NOTES 56)")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);

REXCVAR_DECLARE(std::string, input_script_snap_dir);
REXCVAR_DEFINE_DOUBLE(ts3_feet_snap, 0.0, "Top Spin 3",
                      "Research: with ts3_feet_log, save four pictures (dip<n>_<a-d> in input_script_snap_dir) when a "
                      "joint goes this many cm below the court (0 = no pictures)")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);

REXCVAR_DEFINE_INT32(ts3_feet_dump, 0, "Top Spin 3",
                     "Research: with ts3_feet_log, write one step's whole pose of each player to the log, this many "
                     "steps after the first pose")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);

namespace {

constexpr const char* kNames[] = {"82203288", "82204B38", "821FC108", "8221FF58", "82304AF8", "8289F628", "828EFB30", "829B6268", "829B6848", "827B46E0", "827C4900", "827C8438", "827E1BE8", "827EC700", "82804D08", "82809788", "829BC960"};
constexpr size_t kCount = std::size(kNames);
std::atomic<uint32_t> g_calls[kCount];

// Every 2 s (checked from the first candidate, which runs often): the calls per second of each.
void Report() {
  static auto last = std::chrono::steady_clock::now();
  const auto now = std::chrono::steady_clock::now();
  const double s = std::chrono::duration<double>(now - last).count();
  if (s < 2.0) {
    return;
  }
  last = now;
  std::string line;
  for (size_t i = 0; i < kCount; ++i) {
    const uint32_t n = g_calls[i].exchange(0, std::memory_order_relaxed);
    if (n) {
      line += fmt::format(" {}:{:.1f}", kNames[i], n / s);
    }
  }
  REXLOG_INFO("ts3 probe: calls per second:{}", line);
}

// Four pictures of the game's output, one after another: the pose is drawn a picture or two after its step.
void SnapDip(uint32_t number) {
  std::thread([number] {
    auto* runtime = rex::Runtime::instance();
    auto* graphics = runtime ? runtime->graphics_system() : nullptr;
    auto* presenter = graphics ? graphics->presenter() : nullptr;
    std::vector<rex::ui::RawImage> images(4);
    for (auto& image : images) {
      if (!presenter || !presenter->CaptureGuestOutput(image)) {
        return;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    for (size_t n = 0; n < images.size(); ++n) {
      const auto& image = images[n];
      const uint32_t w = image.width, h = image.height, row = (w * 3 + 3) & ~3u;
      uint8_t header[54] = {'B', 'M'};
      const auto put = [&](int at, uint32_t v) { std::memcpy(header + at, &v, 4); };
      put(2, 54 + row * h), put(10, 54), put(14, 40), put(18, w), put(22, h), put(34, row * h);
      header[26] = 1, header[28] = 24;
      std::ofstream out(std::filesystem::path(REXCVAR_GET(input_script_snap_dir)) /
                            fmt::format("dip{:02}_{}.bmp", number, char('a' + n)),
                        std::ios::binary);
      out.write(reinterpret_cast<const char*>(header), sizeof(header));
      std::vector<uint8_t> line(row, 0);
      for (uint32_t y = h; y-- > 0;) {
        const uint8_t* from = image.data.data() + size_t(y) * image.stride;
        for (uint32_t x = 0; x < w; ++x) {
          line[x * 3] = from[x * 4 + 2], line[x * 3 + 1] = from[x * 4 + 1], line[x * 3 + 2] = from[x * 4];
        }
        out.write(reinterpret_cast<const char*>(line.data()), row);
      }
    }
  }).detach();
}

}  // namespace

REX_HOOK_RAW(sub_82203288) {
  g_calls[0].fetch_add(1, std::memory_order_relaxed);
  if (REXCVAR_GET(ts3_probe_calls)) {
    Report();
  }
  __imp__sub_82203288(ctx, base);
}

REX_HOOK_RAW(sub_82204B38) {
  g_calls[1].fetch_add(1, std::memory_order_relaxed);
  __imp__sub_82204B38(ctx, base);
}

REX_HOOK_RAW(sub_821FC108) {
  g_calls[2].fetch_add(1, std::memory_order_relaxed);
  __imp__sub_821FC108(ctx, base);
}

REX_HOOK_RAW(sub_8221FF58) {
  g_calls[3].fetch_add(1, std::memory_order_relaxed);
  __imp__sub_8221FF58(ctx, base);
}

REX_HOOK_RAW(sub_82304AF8) {
  g_calls[4].fetch_add(1, std::memory_order_relaxed);
  __imp__sub_82304AF8(ctx, base);
}

REX_HOOK_RAW(sub_8289F628) {
  g_calls[5].fetch_add(1, std::memory_order_relaxed);
  __imp__sub_8289F628(ctx, base);
}

REX_HOOK_RAW(sub_828EFB30) {
  g_calls[6].fetch_add(1, std::memory_order_relaxed);
  __imp__sub_828EFB30(ctx, base);
}

REX_HOOK_RAW(sub_829B6268) {
  g_calls[7].fetch_add(1, std::memory_order_relaxed);
  __imp__sub_829B6268(ctx, base);
}

REX_HOOK_RAW(sub_829B6848) {
  g_calls[8].fetch_add(1, std::memory_order_relaxed);
  __imp__sub_829B6848(ctx, base);
}

REX_HOOK_RAW(sub_827B46E0) {
  g_calls[9].fetch_add(1, std::memory_order_relaxed);
  __imp__sub_827B46E0(ctx, base);
}

REX_HOOK_RAW(sub_827C4900) {
  g_calls[10].fetch_add(1, std::memory_order_relaxed);
  __imp__sub_827C4900(ctx, base);
}

REX_HOOK_RAW(sub_827C8438) {
  g_calls[11].fetch_add(1, std::memory_order_relaxed);
  __imp__sub_827C8438(ctx, base);
}

REX_HOOK_RAW(sub_827E1BE8) {
  g_calls[12].fetch_add(1, std::memory_order_relaxed);
  __imp__sub_827E1BE8(ctx, base);
}

REX_HOOK_RAW(sub_827EC700) {
  g_calls[13].fetch_add(1, std::memory_order_relaxed);
  __imp__sub_827EC700(ctx, base);
}

REX_HOOK_RAW(sub_82804D08) {
  g_calls[14].fetch_add(1, std::memory_order_relaxed);
  __imp__sub_82804D08(ctx, base);
}

REX_HOOK_RAW(sub_82809788) {
  g_calls[15].fetch_add(1, std::memory_order_relaxed);
  __imp__sub_82809788(ctx, base);
}

REX_HOOK_RAW(sub_829BC960) {
  g_calls[16].fetch_add(1, std::memory_order_relaxed);
  __imp__sub_829BC960(ctx, base);
}

namespace {

// The last steps of every pose, for ts3_feet_log: written out when a player's hips or legs were deep in the court.
std::mutex g_trace_mutex;
std::deque<std::string> g_trace;
std::atomic<uint32_t> g_pose_step{0};

void Trace(std::string line) {
  std::lock_guard lock(g_trace_mutex);
  g_trace.push_back(std::move(line));
  if (g_trace.size() > 1200) {
    g_trace.pop_front();
  }
}

}  // namespace

// CAnimationEvolution's update: r3 = the module, r4 = the frame wanted. If it isn't the last one (+ 0x160), [+ 0x120] gives
// the raw pose for it (+ 0xD8: + 0 the joints' places, the hips' first), then 82746A70 lets the list at + 0x128
// (+ 0x12C = how many) correct it and copies the result to + 0x194.
REX_HOOK_RAW(sub_82748A28) {
  const uint32_t module = ctx.r3.u32, frame = ctx.r4.u32;
  __imp__sub_82748A28(ctx, base);
  if (REXCVAR_GET(ts3_feet_log)) {
    const auto hips = [&](uint32_t pose) {
      const uint32_t places = REX_LOAD_U32(module + pose);
      return places ? std::bit_cast<float>(uint32_t(REX_LOAD_U32(places + 4))) : 0.0f;
    };
    const uint32_t source = REX_LOAD_U32(module + 0x120);
    Trace(fmt::format("step {} evolution {:08X} frame {} source {:08X} {:08X}, raw hips {:.2f}, corrected {:.2f}, {} corrections",
                      g_pose_step.load(), module, int32_t(frame), source, source ? REX_LOAD_U32(source) : 0, hips(0xD8),
                      hips(0x194), REX_LOAD_U32(module + 0x12C)));
  }
}

// CAnimMatrixSync's update, once a step and player: takes the step's finished pose. From its code, the matrix
// builder's (sub_8274C050) and one written-out pose (run shots_a, NOTES 63): y is up, in cm; module + 0x20 = the
// joints' places relative to their parent (the first is the hips'), + 0x34 = the player's place on the court,
// + 0x90 = the matrix count, + 0x10 / 0x14 / 0x18 = three sets of matrices. Set + 0x14 is the joints in the player's
// own space, the court at 0: matrix 0 is the player itself, 1 to 69 the joints, the rest unused.
// If a player is seen in the ground and these heights stay as usual, the drawing is wrong, not the match.
REX_HOOK_RAW(sub_829C4B00) {
  const uint32_t module = ctx.r3.u32;
  if (REXCVAR_GET(ts3_feet_log) && REX_LOAD_U8(module + 0x8B4)) {
    struct Range {
      float low = 1e9f, high = -1e9f;
      void Add(float v) { low = std::min(low, v), high = std::max(high, v); }
    };
    struct Player {
      uint32_t name = 0, steps = 0;
      Range root, extra, lowest;
      uint32_t dip = 0;  // steps with a joint more than 1 cm below the court, this time
      float deepest = 0.0f, hips = 0.0f;
      uint32_t joint = 0, first_step = 0, total = 0;
      bool pictures = false;
      std::chrono::steady_clock::time_point since{};
    };
    static Player players[4];
    static std::mutex mutex;
    const auto value = [&](uint32_t address) { return std::bit_cast<float>(uint32_t(REX_LOAD_U32(address))); };
    const uint32_t name = REX_LOAD_U32(module + 4), positions = REX_LOAD_U32(module + 0x20);
    const uint32_t extra = REX_LOAD_U32(module + 0x34), count = REX_LOAD_U32(module + 0x90);
    std::lock_guard lock(mutex);
    const auto player = std::find_if(std::begin(players), std::end(players),
                                     [&](const Player& p) { return p.name == name || !p.name; });
    if (player != std::end(players) && positions && extra && count <= 512) {
      const auto now = std::chrono::steady_clock::now();
      if (!player->name) {
        player->name = name, player->since = now;
      }
      ++player->steps;
      // The whole pose once: + 0x20 the positions, + 0x38 / 0x3C / 0x40 the matrices this function copies out.
      static uint32_t dumped[4];
      const size_t slot = player - players;
      if (const uint32_t at = uint32_t(REXCVAR_GET(ts3_feet_dump)); at && ++dumped[slot] == at) {
        const uint32_t bones = REX_LOAD_U32(module + 0x8C);
        REXLOG_INFO("ts3 pose: player {:08X}, {} positions, {} matrices", name, bones, count);
        for (uint32_t i = 0; i < bones && i < 256; ++i) {
          const uint32_t p = positions + 12 * i;
          REXLOG_INFO("ts3 pose: {:08X} p{} {:.3f} {:.3f} {:.3f}", name, i, value(p), value(p + 4), value(p + 8));
        }
        for (uint32_t set : {0x38u, 0x3Cu, 0x40u, 0x10u}) {
          const uint32_t matrices = REX_LOAD_U32(module + set);
          for (uint32_t i = 0; matrices && i < count; ++i) {
            std::string line;
            for (uint32_t k = 0; k < 16; ++k) {
              line += fmt::format(" {:.3f}", value(matrices + 64 * i + 4 * k));
            }
            REXLOG_INFO("ts3 pose: {:08X} m{:X}.{}{}", name, set, i, line);
          }
        }
      }
      player->root.Add(value(positions + 4));
      player->extra.Add(value(extra + 4));
      const uint32_t joints = REX_LOAD_U32(module + 0x14);
      float low = 1e9f;
      uint32_t lowest_joint = 0;
      // 1 to 11: hips, legs, feet. (Later ones include a racket that is put away 4 m down between games.)
      for (uint32_t i = 1; joints && i < 12 && i < count; ++i) {
        if (const float y = value(joints + 64 * i + 0x34); y < low) {
          low = y, lowest_joint = i;
        }
      }
      player->lowest.Add(low);
      ++player->total;
      Trace(fmt::format("step {} player {:08X}: hips {:.2f} {:.2f} {:.2f}, lowest {:.2f} (joint {}), on the court {:.1f} {:.1f}",
                        ++g_pose_step, name, value(positions), value(positions + 4), value(positions + 8), low, lowest_joint,
                        value(extra), value(extra + 8)));
      static uint32_t dips = 0;
      if (low < -1.0f) {
        if (!player->dip++) {
          player->deepest = 0.0f, player->first_step = player->total, player->pictures = false;
        }
        if (low < player->deepest) {
          player->deepest = low, player->joint = lowest_joint, player->hips = value(positions + 4);
        }
        const double limit = REXCVAR_GET(ts3_feet_snap);
        if (limit > 0.0 && low < -limit && !player->pictures && dips < 60) {
          player->pictures = true;
          SnapDip(++dips);
          REXLOG_INFO("ts3 dip {}: player {:08X}, joint {} at {:.2f}, hips {:.2f}", dips, name, lowest_joint, low,
                      value(positions + 4));
        }
      } else if (player->dip) {
        REXLOG_INFO("ts3 dip: player {:08X}, {} steps from its step {}, deepest {:.2f} (joint {}), hips {:.2f}", name,
                    player->dip, player->first_step, player->deepest, player->joint, player->hips);
        player->dip = 0;
        if (player->deepest < -15.0f) {
          std::lock_guard trace(g_trace_mutex);
          for (const std::string& line : g_trace) {
            REXLOG_INFO("ts3 trace: {}", line);
          }
          g_trace.clear();
        }
      }
      if (now - player->since >= std::chrono::seconds(2)) {
        REXLOG_INFO("ts3 feet: player {:08X}, {} steps, heights: hips {:.2f} to {:.2f}, player {:.2f} to {:.2f}, "
                    "lowest joint {:.2f} to {:.2f}",
                    name, player->steps, player->root.low, player->root.high, player->extra.low,
                    player->extra.high, player->lowest.low, player->lowest.high);
        player->root = player->extra = player->lowest = {};
        player->steps = 0;
        player->name = name, player->since = now;
      }
    }
  }
  __imp__sub_829C4B00(ctx, base);
}
