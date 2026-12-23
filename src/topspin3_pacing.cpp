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
#include <cmath>
#include <iterator>
#include <string>
#include <vector>

#include <fmt/format.h>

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
                    "Every 2 s: pictures, steps, extra steps and pictures without a step; and each rally's length by the "
                    "real clock, in pictures and in steps")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);

REXCVAR_DEFINE_BOOL(ts3_match_state_log, false, "Top Spin 3/Debug",
                    "Research: the game mode's changes, and every step's changes in the match state (offsets that change "
                    "seldom), with the step number")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);

REXCVAR_DEFINE_BOOL(ts3_sequencer_log, false, "Top Spin 3/Debug",
                    "Research: what changes from picture to picture in the shot sequencer and the objects it points to; a "
                    "value that changes in every picture is logged once, when it stops")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);

namespace {

std::atomic<uint32_t> g_core_runs{0};  // the UI's and commands' updates, for the log
std::atomic<uint32_t> g_match_step{0};  // GameplayState + 0x220, for the logs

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

// The shot sequencer runs once a picture, outside the step list, so a second step needs two things from it (NOTES 64):
// its waits count pictures, and it reads flags the match raises for one step only.
constexpr uint32_t kWaitCommand = 0x803CD57F;         // a shot script's "wait N"
constexpr uint32_t kHoldCommand = 0x0987BD5B;         // "until the ball is dead and N have passed" (82844860), after a point
constexpr uint32_t kStepFlags[] = {0x62, 0x85};       // in the object at sequencer + 0x10C: 0x85 = the point is over
std::atomic<uint32_t> g_raised[std::size(kStepFlags)];  // the object whose flag a step raised, until the sequencer ran

bool g_flags_read = false;  // main thread only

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
  REXLOG_INFO("ts3 steps: {:.1f} pictures/s, {:.1f} steps/s ({} extra, {} pictures without a step), UI {:.1f}/s",
              g_counts.pictures / s, g_counts.steps / s, g_counts.extra, g_counts.empty, g_core_runs.exchange(0) / s);
  g_counts = {};
  last = now;
}

// Each stretch of rally (from the wait for the serve to the cut after the point): begin and end.
void LogRally(std::chrono::steady_clock::time_point now, bool rally, uint32_t steps, bool late) {
  static bool was = false;
  static std::chrono::steady_clock::time_point begin;
  static uint32_t pictures = 0, total = 0, late_ones = 0;
  if (rally != was) {
    if (rally) {
      REXLOG_INFO("ts3 rally: begins, clock {}", StepMode() == Mode::kOff ? "off" : StepMode() == Mode::kSlow ? "slow" : "both");
      begin = now;
      pictures = total = late_ones = 0;
    } else {
      REXLOG_INFO("ts3 rally: ends after {:.3f} s, {} pictures, {} steps, {} late pictures",
                  std::chrono::duration<double>(now - begin).count(), pictures, total, late_ones);
    }
    was = rally;
  }
  ++pictures;
  total += steps;
  late_ones += late;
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
  // The first picture, a load, a hitch: not time the player saw. A change between rally and cut scene: the first three
  // pictures don't count (long, and one had the other number of steps), so a rally at a steady 60 begins without a debt.
  static bool were_two = false;
  static int settling = 0;
  if (two_steps != were_two) {
    were_two = two_steps;
    settling = 3;
  }
  if (elapsed > 0.25 || settling > 0) {
    g_debt = due;
    settling = std::max(settling - 1, 0);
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
  const bool rally = !two_steps && Active(base, FindModule(ctx, base, kRally));
  if (two_steps) {  // a cut scene: nothing of the last point is left to tell (a pause keeps it)
    for (auto& raised : g_raised) {
      raised = 0;
    }
  }
  if (!rally) {
    g_debt = std::min(g_debt, 0.0);  // a pause, a replay: nothing there can make up for it, and it isn't the next rally's
  }
  g_extra_step = mode != Mode::kOff && rally && g_debt >= 0.9;
  if (g_extra_step) {
    g_debt -= 1.0;
    ++g_counts.extra;
  }
  const uint32_t steps = uint32_t(due) + (g_extra_step ? 1 : 0);
  g_counts.steps += steps;
  if (REXCVAR_GET(ts3_step_clock_log)) {
    LogRally(now, rally, steps, elapsed * kStepsPerSecond - due > 0.4);
  }
  // At most one step is carried over: below 30 pictures a second the match slows down, as stock does below 60.
  g_debt = std::clamp(g_debt, mode == Mode::kBoth ? -1.0 : -0.5, 1.0);
  // The display's rate is never exactly 60 (59.94 would add a step every 17 s): what is left over fades while each
  // picture takes its own time. At other rates it is needed in full.
  if (std::abs(elapsed * kStepsPerSecond - due) < 0.05) {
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
  if (StepMode() != Mode::kOff || REXCVAR_GET(ts3_step_clock_log)) {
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
    if (name == kCore) {
      if (g_skip_core.exchange(false, std::memory_order_acq_rel)) {
        return;
      }
      ++g_core_runs;
    }
  }
  __imp__sub_829997A0(ctx, base);
}

// CGameModeSelector's update, once a picture: + 0x14 the wanted mode, + 0x18 the current one.
// It runs before the steps and switches their modules at once: a picture that was to get a second rally step gets the cut
// scene's own two instead, so the shot scripts' waits must not count one more.
REX_HOOK_RAW(sub_82951BA0) {
  if (g_extra_step || REXCVAR_GET(ts3_match_state_log)) {
    const uint32_t wanted = REX_LOAD_U32(REX_LOAD_U32(ctx.r3.u32 + 0x14));
    const uint32_t current = REX_LOAD_U32(REX_LOAD_U32(ctx.r3.u32 + 0x18));
    if (wanted != current) {
      if (REXCVAR_GET(ts3_match_state_log)) {
        REXLOG_INFO("ts3 mode: {:08X} -> {:08X} at step {}", current, wanted, g_match_step.load());
      }
      g_extra_step = false;
    }
  }
  __imp__sub_82951BA0(ctx, base);
}

// The match's step (it raises GameplayState + 0x220).
REX_HOOK_RAW(sub_827EF098) {
  const uint32_t self = ctx.r3.u32;
  __imp__sub_827EF098(ctx, base);
  if (StepMode() != Mode::kOff) {
    const uint32_t flags = REX_LOAD_U32(self + 0x54);
    for (size_t i = 0; flags && i < std::size(kStepFlags); ++i) {
      if (REX_LOAD_U8(flags + kStepFlags[i])) {
        g_raised[i] = flags;
      }
    }
  }
  if (!REXCVAR_GET(ts3_match_state_log)) {
    return;
  }
  constexpr uint32_t kSize = 0x300;
  static std::vector<uint32_t> before(kSize / 4);
  static std::vector<uint32_t> changes(kSize / 4);
  const uint32_t state = REX_LOAD_U32(self + 0x40);
  g_match_step = REX_LOAD_U32(state + 0x220);
  std::string line;
  for (uint32_t i = 0; i < kSize / 4; ++i) {
    const uint32_t value = REX_LOAD_U32(state + 4 * i);
    if (value != before[i] && ++changes[i] <= 150) {
      line += fmt::format(" +{:X}:{:X}>{:X}", 4 * i, before[i], value);
    }
    before[i] = value;
  }
  if (!line.empty()) {
    REXLOG_INFO("ts3 state: step {}:{}", g_match_step.load(), line);
  }
}

// Reads the two flags, called by the update below in two of the sequencer's states.
REX_HOOK_RAW(sub_82857608) {
  g_flags_read = true;
  __imp__sub_82857608(ctx, base);
}

// CInGameSequencerBegin, once a rally picture, before its steps: reads what the last picture's steps left. A flag that
// the first of two steps raised is down again by now; show it for this one update.
REX_HOOK_RAW(sub_82857978) {
  if (StepMode() == Mode::kOff) {
    __imp__sub_82857978(ctx, base);
    return;
  }
  const uint32_t sequencer = REX_LOAD_U32(ctx.r3.u32 + 0x10);
  const uint32_t flags = sequencer ? REX_LOAD_U32(sequencer + 0x10C) : 0;
  uint32_t shown = 0, offset = 0;
  for (size_t i = 0; i < std::size(kStepFlags) && !shown; ++i) {
    if (const uint32_t raised = g_raised[i].exchange(0); raised && raised == flags && !REX_LOAD_U8(flags + kStepFlags[i])) {
      offset = kStepFlags[i];
      shown = flags + offset;
      REX_STORE_U8(shown, 1);
    }
  }
  g_flags_read = false;
  __imp__sub_82857978(ctx, base);
  if (shown) {
    REX_STORE_U8(shown, 0);
    // It reads them in two of its states only; in the others stock misses them too.
    REXLOG_INFO("ts3 step clock: flag + {:X} was up for the first of two steps only, shown to the sequencer now ({})",
                offset, g_flags_read ? "read" : "not read");
  }
}

// One command of a shot script (r4): + 0x10 its run (+ 0xC = pictures waited so far), + 0x14 the part it is at (+ 4 = its
// kind). Both waits add one a picture; a picture with two steps is worth two.
REX_HOOK_RAW(sub_82858E30) {
  const uint32_t command = ctx.r4.u32;
  if (REXCVAR_GET(ts3_sequencer_log) && command) {
    static uint32_t last_command = 0, last_part = 0, calls = 0;
    const uint32_t run = REX_LOAD_U32(command + 0x10), part = REX_LOAD_U32(command + 0x14);
    if (command != last_command || part != last_part || ++calls % 15 == 0) {
      REXLOG_INFO("ts3 shot: command {:08X} part {:08X} kind {:08X}, run {:08X} waited {}, extra step {}, step {}", command, part,
                  part ? REX_LOAD_U32(part + 4) : 0, run, run ? REX_LOAD_U32(run + 0xC) : 0, g_extra_step, g_match_step.load());
      last_command = command;
      last_part = part;
      calls = 0;
    }
  }
  if (g_extra_step && command) {
    const uint32_t run = REX_LOAD_U32(command + 0x10), part = REX_LOAD_U32(command + 0x14);
    const uint32_t kind = part ? REX_LOAD_U32(part + 4) : 0;
    if (run && (kind == kWaitCommand || kind == kHoldCommand)) {
      if (const uint32_t waited = REX_LOAD_U32(run + 0xC); waited && waited < 0x10000) {
        REX_STORE_U32(run + 0xC, waited + 1);
      }
    }
  }
  __imp__sub_82858E30(ctx, base);
}

// The shot sequencer's update, once a picture in every mode (it asks for the cut scene after a point).
REX_HOOK_RAW(sub_828556B0) {
  const uint32_t self = ctx.r3.u32;
  __imp__sub_828556B0(ctx, base);
  if (!REXCVAR_GET(ts3_sequencer_log)) {
    return;
  }
  struct Region {
    uint32_t pointer, size;  // 0 = the sequencer itself, else the offset of the pointer to it
    uint32_t address = 0;
    std::vector<uint32_t> before, first, streak;
  };
  static Region regions[] = {{0, 0x20C}, {0x10C, 0x100}, {0x9C, 0x200}, {0xF4, 0x380}, {0xF8, 0x200}, {0xBC, 0x100}, {0xCC, 0x100}};
  static uint32_t picture = 0;
  ++picture;
  std::string line;
  for (Region& r : regions) {
    const uint32_t address = r.pointer ? REX_LOAD_U32(self + r.pointer) : self;
    const uint32_t words = r.size / 4;
    if (address != r.address) {
      line += fmt::format(" [{:X}] at {:08X}", r.pointer, address);
      r.address = address;
      r.before.assign(words, 0);
      r.first.assign(words, 0);
      r.streak.assign(words, 0);
      for (uint32_t i = 0; address && i < words; ++i) {
        r.before[i] = REX_LOAD_U32(address + 4 * i);
      }
      continue;
    }
    for (uint32_t i = 0; address && i < words; ++i) {
      const uint32_t value = REX_LOAD_U32(address + 4 * i);
      if (value != r.before[i]) {
        if (++r.streak[i] == 1) {
          r.first[i] = r.before[i];
        }
        if (r.streak[i] <= 2) {
          line += fmt::format(" {:X}+{:X}:{:X}>{:X}", r.pointer, 4 * i, r.before[i], value);
        }
      } else if (r.streak[i]) {
        if (r.streak[i] > 2) {
          line += fmt::format(" {:X}+{:X}:ran {} pictures {:X}>{:X}", r.pointer, 4 * i, r.streak[i], r.first[i], value);
        }
        r.streak[i] = 0;
      }
      r.before[i] = value;
    }
  }
  if (!line.empty()) {
    REXLOG_INFO("ts3 seq: picture {}, step {}:{}", picture, g_match_step.load(), line);
  }
}
