// topspin3 - research probe: how often candidate functions run, to find the game's per-frame
// time step (frame-rate work, PLAN 4). Off unless ts3_probe_calls is set; the hooks only count.

#include <atomic>
#include <chrono>
#include <iterator>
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
