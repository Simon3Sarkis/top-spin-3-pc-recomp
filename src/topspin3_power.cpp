// Top Spin 3: less host CPU spent waiting, so a power-capped APU (the Steam Deck's 15 W) has more left
// for its GPU. Stock behaviour unless the switches below are set.

#include <chrono>
#include <cstdint>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/thread.h>

#include "generated/default/topspin3_init.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

REXCVAR_DEFINE_INT32(ts3_fence_wait_spin_us, 200, "Top Spin 3",
                     "D3D fence wait: spin this long before sleeping between fence checks");
#if defined(_WIN32)
// Native Windows timers snap 100 us sleeps to 0.5-1.5 ms ticks, which stalls the command processor
// as per-frame fence checks grow during a match. Default to 0 (spin) on Windows; Linux/Steam Deck
// honours fine sleeps to save APU power.
constexpr int32_t kDefaultFenceWaitSleepUs = 0;
#else
constexpr int32_t kDefaultFenceWaitSleepUs = 100;
#endif
REXCVAR_DEFINE_INT32(ts3_fence_wait_sleep_us, kDefaultFenceWaitSleepUs, "Top Spin 3",
                     "D3D fence wait: sleep between fence checks after the spin (0 = always spin, the "
                     "game's own behaviour; 100 us on Linux/Steam Deck cuts 13.9 -> 11.8 W; default 0 "
                     "on Windows where NtDelayExecution snaps to 0.5-1.5 ms timer ticks)");

namespace {

// Sub-millisecond sleep. Win32 Sleep() has 1 ms granularity; NtDelayExecution takes 100 ns units and
// Wine / Proton honours fine values.
void SleepMicroseconds(int64_t us) {
#if defined(_WIN32)
  using NtDelayExecutionFn = LONG(NTAPI*)(BOOLEAN, PLARGE_INTEGER);
  static const auto nt_delay = reinterpret_cast<NtDelayExecutionFn>(
      GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtDelayExecution"));
  if (nt_delay) {
    LARGE_INTEGER interval;
    interval.QuadPart = -us * 10;  // relative, 100 ns units
    nt_delay(FALSE, &interval);
    return;
  }
#endif
  rex::thread::Sleep(std::chrono::microseconds(us));
}

}  // namespace

// sub_821A2500: one step of the D3D runtime's BlockOnFence loop, the same code as FIFA Street 3's
// sub_82505678 (8 x db16cyc hints, the GPU-written fence at [device+10896], a 5000-tick hang check).
// On Xenon the hints hand the core to the other hardware thread; recompiled they do nothing and the
// wait spins a host core. The original step runs every time (fence compare, hang check and return value
// untouched); once a wait has lasted ts3_fence_wait_spin_us, a host sleep goes between steps.
REX_HOOK_RAW(sub_821A2500) {
  const int32_t sleep_us = REXCVAR_GET(ts3_fence_wait_sleep_us);
  if (sleep_us > 0) {
    thread_local std::chrono::steady_clock::time_point wait_start;
    thread_local std::chrono::steady_clock::time_point last_step;
    const auto now = std::chrono::steady_clock::now();
    // Consecutive polls inside the same BlockOnFence spin are microseconds apart (last_step is
    // updated after any sleep too). A gap > 250 us means the game returned to do work and started a
    // new wait — reset wait_start so separate fence checks in a frame do not fuse into one sleep.
    if (now - last_step > std::chrono::microseconds(250)) {
      wait_start = now;
    }
    last_step = now;
    if (now - wait_start > std::chrono::microseconds(REXCVAR_GET(ts3_fence_wait_spin_us))) {
      SleepMicroseconds(sleep_us);
      last_step = std::chrono::steady_clock::now();
    }
  }
  __imp__sub_821A2500(ctx, base);
}

#ifndef _WIN32
#include <sys/prctl.h>
#include <cstdlib>
namespace {
// Profiling aid for the native Linux build (as Forza 3's FORZA3_ALLOW_PTRACE): with TS3_ALLOW_PTRACE=1 any
// process of the same user may attach (SteamOS has kernel.yama.ptrace_scope = 1), so
// tools/deck/stacksample.sh (eu-stack) can sample a running game. Off unless the variable is set.
struct AllowPtraceIfRequested {
  AllowPtraceIfRequested() {
    const char* value = std::getenv("TS3_ALLOW_PTRACE");
    if (value && value[0] == '1') prctl(PR_SET_PTRACER, PR_SET_PTRACER_ANY, 0, 0, 0);
  }
} allow_ptrace_if_requested;
}  // namespace
#endif
