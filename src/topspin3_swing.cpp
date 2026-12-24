// Top Spin 3: the swing corrections keep their rotations (players sank into the court while hitting; NOTES 68).

#include <atomic>
#include <cstdint>
#include <vector>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>

#include "generated/default/topspin3_init.h"

REXCVAR_DEFINE_BOOL(ts3_swing_correction_fix, true, "Top Spin 3",
                    "Load the swing corrections as the console does (off: players can sink into the court while hitting)")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);

// Makes a delta-compressed clip ready after loading: turns the bytes of its floats round (r3 + 0x60 the data, + 0x64 its
// size, + 0x50 where the floats begin). The game moves each float through a floating-point register before it is turned.
// The number 2.0, the mark for "work w out yourself" in a stored rotation, is 0x00000040 then, a denormal. The console's
// lfs / stfs keep it, but the SDK's scalar code flushes denormals to 0, so three of four marks were lost, and with w = 0 the
// blend (8285FEF8) pulled each joint through its parent. Turn the words the game changed round again, with integers.
REX_HOOK_RAW(sub_8285AC38) {
  const uint32_t clip = ctx.r3.u32;
  const uint32_t data = REX_LOAD_U32(clip + 0x60), size = REX_LOAD_U32(clip + 0x64), first = REX_LOAD_U32(clip + 0x50);
  std::vector<uint32_t> raw;
  if (data && first < size && size < 0x1000000) {
    raw.resize((size - first) / 4);
    for (size_t i = 0; i < raw.size(); ++i) {
      raw[i] = REX_LOAD_U32(data + first + uint32_t(4 * i));
    }
  }
  __imp__sub_8285AC38(ctx, base);

  uint32_t marks = 0, lost = 0, repaired = 0;
  for (size_t i = 0; i < raw.size(); ++i) {
    const uint32_t at = data + first + uint32_t(4 * i), now = REX_LOAD_U32(at), right = __builtin_bswap32(raw[i]);
    if (raw[i] == 0x00000040 || raw[i] == 0x000000C0) {  // 2.0 and -2.0
      ++marks;
      lost += now != right;
    }
    if (now != raw[i] && now != right && REXCVAR_GET(ts3_swing_correction_fix)) {  // (a word it left alone is no float)
      REX_STORE_U32(at, right);
      ++repaired;
    }
  }
  static std::atomic<uint32_t> clips{0}, all_marks{0}, all_lost{0}, all_repaired{0};
  all_marks += marks;
  all_lost += lost;
  all_repaired += repaired;
  if (const uint32_t n = ++clips; n == 1 || n % 1000 == 0 || n == 2006) {
    REXLOG_INFO("ts3 swing corrections: {} loaded, {} of {} rotation marks lost on the way, {} words put right", n,
                all_lost.load(), all_marks.load(), all_repaired.load());
  }
}
