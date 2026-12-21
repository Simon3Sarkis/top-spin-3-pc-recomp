// topspin3 - game speed by the clock instead of by the picture count (NOTES 56). Off by default.
//
// The game has no clock in its main loop: every picture advances the match by a fixed 1/60 s step. Its
// in-game schedule is data (SystemData.bin, "InGame" part) and has two shapes, chosen by game mode:
//   ThreadingCommon60  rallies, pause, 60 FPS replays: one step a picture
//   ThreadingCommon30  cut scenes, 30 FPS replays: two steps a picture, with the frame hand-over
//                      (pose, position, frame buffers) between them
// So the game already knows how to do two steps in one picture. ts3_step_clock uses that:
//   off    stock: a slow picture slows the match, a fast display speeds it up
//   slow   a rally picture that took longer than a step gets a second one (ThreadingCommon30's way), so
//          the speed holds down to 30 pictures a second
//   both   also: a picture that comes before the next step is due draws without a step, so the match runs
//          at the right speed at any rate. Those pictures show the same moment again.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <string>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>

#include "generated/default/topspin3_init.h"

REXCVAR_DEFINE_STRING(ts3_step_clock, "off", "Top Spin 3",
                      "Match speed by the clock: off = one step a picture (the console), slow = a second step "
                      "when a picture took too long, both = also no step when the display is faster than 60")
    .allowed({"off", "slow", "both"})
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);
REXCVAR_DEFINE_BOOL(ts3_step_clock_log, false, "Top Spin 3/Debug",
                    "Every 2 s: pictures, steps, extra steps and pictures without a step")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);

namespace {

// Module instance names (CRC32, module + 4) in the in-game schedule.
constexpr uint32_t kThreading = 0x52D5BBD5;         // the whole in-game picture
constexpr uint32_t kThreadingCommon60 = 0x15B32E01;
constexpr uint32_t kThreadingCommon30 = 0x64E48243;
constexpr uint32_t kCore = 0x42B2342C;              // pads, UI, commands
constexpr uint32_t kRally = 0xA63724A7;             // RallyProcessThreaded
constexpr uint32_t kDisplayProtected = 0x06FCA2DC;  // the drawing half of the picture
constexpr uint32_t kDisplayUnprotected = 0x201756FE;

constexpr double kStepsPerSecond = 60.0;

enum class Mode { kOff, kSlow, kBoth };

Mode StepMode() {
  static const Mode mode = [] {
    const std::string value = REXCVAR_GET(ts3_step_clock);
    return value == "both" ? Mode::kBoth : value == "slow" ? Mode::kSlow : Mode::kOff;
  }();
  return mode;
}

// Main thread only.
double g_debt = 0.0;        // steps the clock is ahead of the game
bool g_extra_step = false;  // this picture gets a second step

// ThreadingCommon30 runs Core on its own before the first step, for modes where the step list leaves it out.
// In a rally the list has it, so the separate run would take the pad's new presses before the rally sees them.
std::atomic<bool> g_skip_core{false};

struct Counts {
  uint32_t pictures = 0, steps = 0, extra = 0, empty = 0;
} g_counts;

// The engine's module by name (0 = not loaded).
uint32_t FindModule(PPCContext& ctx, uint8_t* base, uint32_t name) {
  ctx.r3.u64 = name;
  sub_829E87C0(ctx, base);
  return ctx.r3.u32;
}

bool Active(uint8_t* base, uint32_t module) {
  return module && REX_LOAD_U8(module + 8);
}

void Update(PPCContext& ctx, uint8_t* base, uint32_t module) {
  ctx.r3.u64 = module;
  ctx.ctr.u64 = REX_LOAD_U32(REX_LOAD_U32(module) + 4);
  REX_CALL_INDIRECT_FUNC(ctx.ctr.u32);
}

void LogCounts(std::chrono::steady_clock::time_point now) {
  static auto last = now;
  const double s = std::chrono::duration<double>(now - last).count();
  if (s < 2.0) {
    return;
  }
  REXLOG_INFO("ts3 steps: {:.1f} pictures/s, {:.1f} steps/s ({} extra, {} pictures without a step)",
              g_counts.pictures / s, g_counts.steps / s, g_counts.extra, g_counts.empty);
  g_counts = {};
  last = now;
}

// One in-game picture.
void Picture(PPCContext& ctx, uint8_t* base, uint32_t threading) {
  using Clock = std::chrono::steady_clock;
  static Clock::time_point last{};
  const auto now = Clock::now();
  const double elapsed = std::chrono::duration<double>(now - last).count();
  last = now;
  if (REXCVAR_GET(ts3_step_clock_log)) {
    LogCounts(now);
  }
  ++g_counts.pictures;

  const bool two_steps = Active(base, FindModule(ctx, base, kThreadingCommon30));
  const double due = two_steps ? 2.0 : 1.0;
  if (elapsed > 0.25) {
    g_debt = due;  // the first picture, a load or a hitch: not time the player saw
  } else {
    g_debt += elapsed * kStepsPerSecond;
  }

  const Mode mode = StepMode();
  if (mode == Mode::kBoth && g_debt < due - 0.5) {
    const uint32_t unprotected = FindModule(ctx, base, kDisplayUnprotected);
    const uint32_t protect = FindModule(ctx, base, kDisplayProtected);
    if (unprotected && protect) {
      ++g_counts.empty;
      Update(ctx, base, protect);
      Update(ctx, base, unprotected);
      return;
    }
  }

  g_debt -= due;
  // A rally picture that is most of a step behind. (Not for online play: both machines count steps together.)
  g_extra_step = !two_steps && g_debt >= 0.9 && Active(base, FindModule(ctx, base, kRally));
  if (g_extra_step) {
    g_debt -= 1.0;
    ++g_counts.extra;
  }
  g_counts.steps += uint32_t(due) + (g_extra_step ? 1 : 0);
  // At most one step is carried over: below 30 pictures a second the match slows down, as stock does below 60.
  g_debt = std::clamp(g_debt, mode == Mode::kBoth ? -1.0 : -0.5, 1.0);
  // The display's rate is never exactly 60 (59.94 would add a step every 17 s): let small errors fade.
  if (g_debt < 0.4 && g_debt > -0.4) {
    g_debt *= 0.98;
  }

  ctx.r3.u64 = threading;
  __imp__sub_829997A0(ctx, base);
  g_extra_step = false;
}

// ThreadingCommon60's place, two steps: ThreadingCommon30, as in a cut scene. False: not loaded.
bool TwoSteps(PPCContext& ctx, uint8_t* base) {
  const uint32_t module = FindModule(ctx, base, kThreadingCommon30);
  if (!module) {
    return false;
  }
  const uint8_t active = REX_LOAD_U8(module + 8);
  REX_STORE_U8(module + 8, 1);
  g_skip_core.store(true, std::memory_order_release);
  ctx.r3.u64 = module;
  __imp__sub_829997A0(ctx, base);  // returns when its threads are done
  g_skip_core.store(false, std::memory_order_release);
  REX_STORE_U8(module + 8, active);
  return true;
}

}  // namespace

// CModuleProcessor's update: runs its list of modules (some on their own threads).
REX_HOOK_RAW(sub_829997A0) {
  if (StepMode() != Mode::kOff) {
    const uint32_t name = REX_LOAD_U32(ctx.r3.u32 + 4);
    if (name == kThreading && Active(base, ctx.r3.u32)) {
      Picture(ctx, base, ctx.r3.u32);
      return;
    }
    if (name == kThreadingCommon60 && g_extra_step) {
      const uint32_t self = ctx.r3.u32;
      if (TwoSteps(ctx, base)) {
        return;
      }
      ctx.r3.u64 = self;
    }
    if (name == kCore && g_skip_core.exchange(false, std::memory_order_acq_rel)) {
      return;
    }
  }
  __imp__sub_829997A0(ctx, base);
}
