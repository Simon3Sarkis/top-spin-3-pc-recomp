// topspin3 - research probe: how often candidate functions run, to find the game's per-frame
// time step (frame-rate work, PLAN 4). Off unless ts3_probe_calls is set; the hooks only count.

#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <iterator>
#include <mutex>
#include <string>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>

#include "generated/default/topspin3_init.h"

REXCVAR_DEFINE_BOOL(ts3_probe_calls, false, "Top Spin 3",
                    "Research: log how many times a few candidate functions run per second "
                    "(the frame-rate work)")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);

REXCVAR_DEFINE_BOOL(ts3_feet_log, false, "Top Spin 3",
                    "Research: every 2 s, how low each player's root and lowest bone went (players sinking into "
                    "the court, NOTES 56)")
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

// CAnimMatrixSync's update, once a step and player: takes the step's finished pose. From its code and the
// matrix builder's (sub_8274C050): module + 0x20 = the bones' positions (3 floats, the first is the root's),
// + 0x34 = one more position of the pose (what it is: not known), + 0x8C = the position count, + 0x10 / 0x14 /
// 0x18 = three sets of bone matrices, + 0x90 = the matrix count. Y is up. Which matrix set is the bones in the
// world is not known either, so all three are logged; where a matrix keeps its position is read off its shape.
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
      Range root, extra, lowest[3];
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
      player->root.Add(value(positions + 4));
      player->extra.Add(value(extra + 4));
      for (uint32_t set = 0; set < 3; ++set) {
        const uint32_t matrices = REX_LOAD_U32(module + 0x10 + 4 * set);
        float low = 1e9f;
        for (uint32_t i = 0; matrices && i < count; ++i) {
          const uint32_t m = matrices + 64 * i;
          const bool rows = value(m + 0x0C) == 0.0f && value(m + 0x1C) == 0.0f && value(m + 0x2C) == 0.0f;
          low = std::min(low, value(m + (rows ? 0x34 : 0x1C)));
        }
        player->lowest[set].Add(low);
      }
      if (now - player->since >= std::chrono::seconds(2)) {
        const auto& l = player->lowest;
        REXLOG_INFO("ts3 feet: player {:08X}, {} steps, heights: root bone {:.2f} to {:.2f}, +34 {:.2f} to {:.2f}, "
                    "lowest bone by matrix set {:.2f} to {:.2f} / {:.2f} to {:.2f} / {:.2f} to {:.2f}",
                    name, player->steps, player->root.low, player->root.high, player->extra.low,
                    player->extra.high, l[0].low, l[0].high, l[1].low, l[1].high, l[2].low, l[2].high);
        *player = {};
        player->name = name, player->since = now;
      }
    }
  }
  __imp__sub_829C4B00(ctx, base);
}
