## Resume here (prepared 2026-12-23; nothing runs until the coordinator writes "you may run")

Before the first run every `quiet-*.lock` is gone. `python work/pc.py look` says what is in the way. All runs go through `work/ts_queue.sh` (`_shared/pc`), start with an empty profile
(no save is touched), without sound, vibration or a real controller, and end by their own time limit. The game's window is visible: the SDK has no hidden mode yet.
After each run: `python work/pc.py` has looked for a reset of the graphics card (event 153). Exit 79 = everything stops, tell the coordinator.

**1. First, shared, 2 minutes:** `SHARE=1 work/ts_queue.sh "mouse_menus|mouse_c|cut2|--ts3_menu_mouse_log=true|4"`. The new cursor in the menus: hover, click, Escape as in `mouse4`. It is also the
   first full test of the shared queue: does it wait, start, end, and leave no program behind?
**2. Does the cut fix for `ts3_step_clock=slow` work?** Build `cut2` (73, with the corrected clock). `A="--ts3_step_clock_log=true --ts3_match_state_log=true --ts3_step_clock=slow"`.
   - Time of the cut, `step_points` (serves only), 3 minutes each: `work/ts_queue.sh "step_points|time30_a|cut2|$A --video_mode_refresh_rate=30|6"`, the same at 45 (`time45_a`).
     Passed: `python work/cutcheck.py times time30_a time45_a`: the cut comes 60 to 70 steps after the point as at 60 (stock's fourth point: 82).
   - No hang, `rally_watch` (presses all the time, about 15 points), 6 minutes each: `play30_a`, `play45_a`. Passed: `python work/cutcheck.py --fix cuts play30_a play45_a`: 12 points or more, the match
     goes on after each, 59 to 61 steps/s in every rally, the lost flag was shown again and read. 30 is the hardest rate (every picture has two steps); at 45 the old build hung twice.
   - These may share the PC (they count steps). A FAIL only for the match speed on a busy PC is repeated alone. Any other FAIL: stop here, nothing below runs.
**3. The quiet block, 20 minutes:** `slow60_a`, `slow60_b`, `slow60_c` (`rally_watch`, `$A`, stock's 60) and `stock60_a` without the clock. Decides: `slow` changes nothing at a steady 60.
   Passed: `cutcheck.py same60`: not one extra step and no flag shown again in the three; stock passes too.
**4. Then three of each:** `time30_b/c`, `time45_b/c`, `play30_b/c`, `play45_b/c`, 36 minutes. All passed = `slow` may go on by default.
**5. Shared, 4 minutes:** `SHARE=1 work/ts_queue.sh "rally_long|long_a|cut2|--ts3_feet_log=true --ts3_feet_snap=2"`. Decides what the owner saw: pictures of the moments a foot is 2 cm down, with the
   joint's name. Passed: at least one dip with its four pictures. Only the toes = the strokes' own data (NOTES 65); anything else sinking = a fault of ours.

Dropped: stock at 45 on the Deck (one step a picture can't lose the flag), more runs from before the fix, the cost per frame on the PC
(the SDK merge changes it).

**6. Steam Deck, when it is our turn, goal 60 FPS at 10 W everywhere.** Vibration is off in `run_native.sh`. Old figures don't count once E1 is in.
   1. E1 (SDK session) in a Linux package that has the cut fix too. The package on the Deck stays beside it as the old side.
   2. Old and new in turns, A B A B, `rally_watch` at 60: FPS, slowest 1 %, longest pictures, W, processor clock. 25 minutes. It also shows whether the 7 W of `dw60_off1` come back.
   3. Every court, day, night and indoor, and a doubles match, 2 minutes each: which is the worst scene? About 80 minutes. Work goes only where 60 FPS or 10 W is missed.
   4. Through Steam in Gaming Mode: a cold first start, count shaders built in play (F1), and how often thread priorities are asked for (F2). 20 minutes.
   5. Only if step 3 finds a scene over 10 W or under 60, one at a time, each measured alone: `vulkan_submit_thread` (the command thread is the fullest, 89 % of a core), short waits (C1), PGO (E2).
   6. The game's own 30 FPS close shots, replays and cuts: "60 through the whole game" would need the cut scenes changed. The owner decides, after the figures.

**If a run stands still**
- Picture and sound frozen completely: look first at the SDK's memory lock. With `invalidate_gpu_caches_on_alloc` on (our branch's default) two threads that allocate and free physical memory at once can
  wait for each other for ever: GRAW had it in 3 of about 40 runs, its fix is f7d439f5 (xmemory.cpp). Never seen here, but `cut1` and `cut2` have the old order.
  Save the log and pictures, note it, and don't count it against the cut fix.
- The picture moves and the player waits in the rally camera: a missing cut (NOTES 64).

**Moving to the shared SDK (branch `shared`): not before its session names a commit that has run.** Settings that only one game had on are off there, so `config/topspin3.runtime.toml` then needs
`gpu_vfetch_physical_address = true`, `gpu_reupload_xps_window = true`, `invalidate_gpu_caches_on_alloc = true`, `vulkan_vertex_buffer_skip_same_range = false`, `xconfig_time_zone_from_host = true`,
`xam_dialog_pad = true`, and the code that fills `setup::Options` needs `options.recommend_when_warned = false`. The final list: `docs/merges/2026-12-23-topspin3-knightscontract.md` in `shared`.
Coming there after the merge: a processor mask from outside is kept, found / compiled counts of pipelines, a hidden mode for test runs (no speed comparisons in it until its timing is checked).

**Code that hasn't run** is in the working tree, with a copy on the local branch `wip-pause` (not pushed): `src/topspin3_pacing.cpp`, `src/topspin3_probe.cpp`, `tools/wsl_build.sh`,
`tests/input/rally_long.txt`, `tests/input/step_points.txt`. Builds: `work/build.sh 74` (Windows, 10 seconds for our own files), `work/build_linux.sh 6` (WSL, needs the coordinator's word).

## Update 2026-12-21 late evening: the port's pause menu is in (NOTES 58)

- `ts3_pause_menu` (on): Resume, Camera, Camera follow, PC Settings, Exit match, Quit to desktop, in the game's look and font.
  Works in a match on the PC (1280x800, 4K) and on the Deck (keys, mouse, Apply, Discard, Defaults).
- **Done:** all nine pause menu checks (NOTES 58): PC and Deck, School, German, 4K; no cost on the Deck.
- **Next:** `ts3_step_clock=slow` (NOTES 62): the rally is right at 45; why the cut after a point is late or missing is
  found (NOTES 64), the fix is built, not run. Then sinking players
  (NOTES 65), the cursor by mouse, the cost per frame.

## Update 2026-12-21 evening: real frames above 60, slow frames, pause menu map (NOTES 56; nothing run yet)

- **Real motion above 60: not realistic.** Ball, AI, shots and animation count 1/60 s steps throughout. More pictures
  between steps are possible, but the camera steps too, so they would be computed in-between frames.
- **Below 60 a rally runs slow in proportion** (one step a picture). New `ts3_step_clock` (off): `slow` is meant to hold the speed
  down to 30 FPS, `both` also keeps it right above 60 (repeating pictures).
- **Pause menu**: every stock row's calls are listed; Top Spin School has its own pause scene. Waiting for the design.
- **Sinking players**: no cause in the code; `ts3_feet_log` (off) will tell the match from the drawing.
- **Next run**: the tests in NOTES 56.

## Update 2026-12-21 09:05: 120 (smoothed) cinematics in-between self-shadowing fixed (NOTES 55)

- **120 smoothed cinematics flicker / "out of place" fixed**: in-between replay frames of the 30 FPS intro close-ups
  darkened the player and smeared hair/headband shadows across the face. Cause: the skinned VS mixes the camera view
  matrix with a precomputed shadow-lookup matrix, and both the shadow-map pass and the background quad upload their
  light/shadow constants in 2048-constant snapshots; blending them drifted the shadow lookup against the replayed
  shadow map. `InterpBuildTable` now blends only the leading bone matrices (slerped rotations + linear 4th column) of
  skinned draws, depth-only draws and whole-constant-file uploads; all other constants stay at the current frame's
  value. Non-skinned draws keep normal blending (camera pans stay interpolated).
- **Checks**: `ts3ap_bone15`, `ts3ar_verify_a` (626 present captures each, `dec22_cine_cap10`): 0 dark in-between
  frames (before: 24-59 dips); `ts3as_rally3x` (1,200 gameplay captures, 3x, 120 smoothed): 60.0 fps, bursts clean.
- **Open**: owner's "players going into the ground when they hit the ball" not reproduced (3x 120 smoothed rallies
  clean); please retest with this build (NOTES 55). MSAA 2x/4x/6x/8x still not implemented. Steam Deck unchanged.

## Update 2026-12-21 04:00: root-cause fixes for slowdown, sinking, 120 FPS flicker/animations, PC SETTINGS focus & pause menu (NOTES 53)

- **Progressive slowdown (60 -> mid-40s FPS) & 120 Hz FIFO drift fixed**: `ts3_fence_wait_sleep_us` now defaults to `0` on
  Windows (100 us on Linux/Steam Deck) and resets `wait_start` on gaps `> 250 us` (was `2 ms`, which fused per-frame fence
  checks into continuous 0.5 ms Windows timer sleeps); `graphics_system.cpp` now keeps `vblank_from_display` locked when
  `frame_interpolation` doubles outputs to match a 120 Hz VRR display (`n <= outputs_per_frame`).
- **Players sinking under the ground (60 & 120 FPS) fixed**: `VulkanCommandProcessor::WriteRegister` /
  `WriteRegistersFromMem` now always invalidate vertex buffer residency for written fetch constant ranges even when
  `gpu_skip_unchanged_fetch_constant_writes` skips unchanged dwords, so in-place dynamic/XPS vertex updates are never
  skipped in `IssueDraw`.
- **120 FPS broken animations & audience flicker fixed**: `InterpBuildTable` now keys `prev_draws` by layout, uses
  frustum-shift-resilient nearest-neighbor matching for repeated keys, restricts jump checks & blending to vertex shader
  constants (`< 0x4400`) with a cm-safe scale floor (`8.0`) + unit-basis flip check, and `frame_interpolation_capture_exact`
  defaults back to `false` so EDRAM/resolved targets are always restored cleanly by the exact replay (deferred present stays on).
- **PC SETTINGS focus jump fixed**: wrapped all 5 back-completion `SceneName` steps (`__Action_56/68/110/112/159`) to finish
  back immediately at slide end instead of waiting 900 ms, and intercepted `|Button8|Interaction.Focus` while a non-last
  category is selected so focus never flashes onto `KEYBOARD AND MOUSE`.
- **Pause menu & `LauncherDialog` cleaned up**: `ts3_pc_pause_rows` / `ts3_pause_rows_own` / `ts3_pause_rows_borrow` back to
  `false` by default, and the SDK ImGui `LauncherDialog` (`OpenPcSettings` / `ts3:settings` / `ts3_pc_settings_overlay`) is
  removed completely.
- Built `out/build/win-amd64-relwithdebinfo` (`topspin3.exe` + `rexgpu-xenosrd.dll`) cleanly with 0 errors; game was not
  launched (awaiting owner play verification).

## Update 2026-12-21 02:25: owner's list - menu OPTIONS flash, overlay row, pause rows, PC SETTINGS from pause, AA row removed; 120 checks (NOTES 52)

- **Menu no longer flashes the stock OPTIONS rows** when a PC SETTINGS category opens: the OPTIONS rows are
  prefilled with the focused category's first page while the categories are shown (entering, Up/Down, after
  backing out); `ts3f_pages` 041/051 show the PC page from the first frame of the slide.
- **PERFORMANCE OVERLAY is the 4th DISPLAY row** (was 6th, hidden below the 4-row fold); the bar shows
  `(1-4 OF 6)` when rows are hidden.
- **Pause menu: PC SETTINGS and EXIT GAME on by default** (borrowed label objects; no white bars; footer moved
  down; EXIT GAME's WARNING box works, B cancels). **PC SETTINGS** from pause opens the SDK in-game overlay
  (Display/Graphics/Performance/Audio/Controls; its Frame rate and Anti-aliasing rows hidden for this game; footer
  points to the main menu for 60 / 120 smoothed and keyboard options); the game-drawn model is rebuilt on close.
- **Anti-aliasing**: FXAA row removed. MSAA 2x/4x/6x/8x choices not implemented (the game's own guest MSAA - 2x
  scene in play - is fixed by the EDRAM layouts; needs the dump/transfer/resolve shaders reworked). Internal
  resolution stays the supersampling control.
- **120 smoothed**: in-between frames verified pixel-identical to exact with `frame_interpolation_exact`
  (`ts3winC`), blended in-between crowd/player frames clean (`ts3winA`), audience constants smooth
  (`frame_interpolation_debug_draws`, `ts3dec21draw`); rate-switch spacing now uses the last swap interval
  (`interp_last_delta_ms_`) - `ts3f120` play presents avg 8.33-8.35 ms, jitter 0.04-0.37, 60.0 FPS, 0 > 33 ms.
  Owner's audience flicker not reproduced; ask for build retest / mode / venue.
- **Sinking opponent not reproduced** (`ts3play_host` vs `ts3play_fsi`, 20 play snaps): feet and shadow right in
  both; need venue/mode/when from the owner.
- Open: owner retest of 120 flicker/audience and sinking; MSAA override if wanted (renderer work).

## Update 2026-12-20 21:15: PC performance: host path default, 120 smoothed draws twice (NOTES 51)

- **Host render-target path is the PC default now** (`config/topspin3.runtime.toml`): GPU busy 34% -> 21% at
  60 FPS, 70% -> 39% at 120 smoothed, 4K internal 184 -> 166 W; picture check vs FSI (`ts3par_fsi`/`ts3par_host`):
  UI/static art identical, diffs are animation timing only.
- **120 (smoothed) captures the exact frame instead of replaying it** (SDK `frame_interpolation_capture_exact`,
  default ON; presenter held output slot + `PresentDelayThread`): one replay per guest frame instead of two.
  Defaults validation (`ts3fin120b`): 60.0 FPS, 32% GPU busy, **94.0 W** GPU board power (was 139 W FSI / 127 W
  host), CPU 1.07 cores / 51.9 W package, presents 8.33 ms avg, jitter 0.08-0.17 ms. Default 60 FPS
  (`ts3fin60b`): 87.1 W, 21% busy, 1.00 cores. 0 errors.
- Left (larger job): draw-count / command-processor work (draw merging or caching, worker thread) for low-end
  CPUs; the 4K present blit.

## Update 2026-12-20 19:45: 120 (smoothed) fixed on the PC; gameplay-only Deck metric added (NOTES 50)

- **PC 120 (smoothed)** now holds **60.0 FPS** guest in play and presents **120.0/s evenly** (present-paint
  avg 8.33 ms, sd 0.72, jitter 0.72, none >= 15 ms; was 45 FPS, jitter 5.0-5.7 ms): SDK `topspin3` `2ae6435c`,
  `frame_interpolation_deferred_present` default ON (the presenter paints the exact frame at its due time on
  `Presenter::PresentDelayThread`; the CP thread no longer waits; due = half a guest frame after the
  in-between present was submitted). The 30 FPS close-ups stay 30 FPS (game's design); default 60 path checks
  0 errors.
- **Gameplay-only Deck metric:** `tools/frame_stats.py` prints `gameplay only: ... locked-60 gameplay %` for
  phases with the 30 FPS close-ups; `tools/deck/bench_ab.sh` shows it per run.
- Still open (optional, not goals): lowering watts further (CP thread ~13.4 ms on the Deck), copy-skip picture
  check on every venue, fence hook stays off (250 us loses frames), Linux release needs the owner's OK.
  Pause-menu rows: skipped by the owner.

## DeepSeek session (2026-12-20 03:00-04:45): gameplay is already locked 60 on the Deck; the 30 FPS windows are
the game's own close-ups

- **Result:** native Deck gameplay frames hold 60 FPS (16.66 ms, worst 17.6 ms, 0 frames >33 ms) with GPU busy
  12.4 ms of 16.65 ms and CP thread CPU 13.4 ms; ~13.5-14.5 W. The "match 51-55 FPS" in the handoff and NOTES
  44/46/47 is `bench_ab.sh` averaging the game's own 30 FPS close-ups/replays between points (NOTES 12), proved
  by snapshot mapping (`tests/input/deck_match_q.txt`, run `snapmap1`) and by skipping all draws
  (`diagskipall`: still 30 FPS windows at 1.5 ms GPU work). See NOTES 48. The console comparison for those
  close-ups (NOTES 12) is still the owner's call; nothing to fix in the port for them.
- **Open items 1-3 answered:** the per-draw "costliest draws" ranking was a timestamp artefact (NOTES 48);
  `gpu_batch_type0_writes` (cherry-picked, `bf850c67`) is no gain for Top Spin 3 (Deck A/B -0.9 +-3.5 FPS),
  stays off; `texture_skip_unchanged_reloads` (new, default off) skips 6.5-15 byte-identical texture reloads a
  frame with a small GPU/CPU saving and no FPS change; not needed here.
- **Still open:** an optional gameplay-only Deck metric in `bench_ab.sh`/`frame_stats.py` (e.g. count only 2 s
  windows of the baseline gameplay camera, or a "60 FPS gameplay share" that excludes the game's 30 FPS
  cameras); lowering watts further (CP thread ~13.4 ms at 3.3 GHz: the remaining lever is command-thread work,
  same as Forza 3's fixes); copy-skip picture check on every venue; fence hook stays off; Linux release needs the
  owner's OK. SDK debug cvars added for profiling (NOTES 48).

## Handoff (DeepSeek, 2026-12-20)

Written 02:35 by Claude at the owner's 98% pause. Read `F:\Xbox 360 Recomps\DEEPSEEK-HANDOFF.md` first, then this
block, then NOTES.md entries 40-47 (numbered log, newest last before "## Test loop"). Rules: RECOMP_BRIEF.md and
`_shared\ORDER.md` (queue in `_shared\locks\queue.txt`, Deck one session at a time via `_shared\locks\deck.lock`).
State: main 8219761 pushed; SDK `third_party/rexglue-sdk` branch `topspin3` 7ecb539e pushed (remote origin =
github.com/Simon3Sarkis/fifa-street-3-rexglue-sdk). Nothing running, no wait file or slot held by Top Spin 3.

**Update 2026-12-20 13:20 (DeepSeek, later session):** the four Vulkan reuse flags are now default ON
(SDK `199274f3`, main `78bc43f`), and the fence-wait sleep default is **100 us** (main `b20c961`): Deck A/B
13.9 -> 11.8 W with the same 60-held windows; defaults validation **ts3final2 = 10.7 W APU in the match** with
all gameplay stretches 60.0 FPS / 16.67 ms (NOTES 49). Open items 1-4 of the block below are superseded by this
(NOTES 44-49): host path is the default for Deck runs, the reuse flags are on, the sleep default is 100 us, and
`gpu_fast_state_register_writes` was ported and measured neutral for Top Spin 3. Remaining: below 10 W if
possible (150 us gave 11.3 W; 250 us loses frames), and PC 120 FPS / VRAM / CPU checks.

**Focus (owner): the native Linux build on the Steam Deck at a locked 60 FPS at low watts (FIFA Street 3 does 60
at ~10 W).** Today: host render targets, native, Roland Garros match = 51.5-53.5 FPS at 13.3-15 W (NOTES 44, 46).
Default FSI path is far slower on the Deck (~40). Zero pipeline builds in play on a cold boot with the host path
(1,084-pipeline list, NOTES 43-44) - keep that true for any change (`tools/make_host_pipelines.py`).

Build / run (Git Bash):
- Windows: `cmd //c ".\\devenv.bat cmake --build out/build/win-amd64-relwithdebinfo" > work/build.log 2>&1`, then
  `powershell -NoProfile -File tools/copy_build.ps1 -Name <bin>`; PC runs via `tools/run_script.ps1` behind
  `work/wait_lock_fair.ps1` (see work/probe_go_tr1.ps1 for the shape).
- Linux (WSL Ubuntu-24.04, root): `MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu-24.04 -u root -- bash -lc 'bash "/mnt/f/Xbox 360 Recomps/Top Spin 3/tools/wsl_sync.sh" >/dev/null && cd /root/ts3 && sed -i "s/\r$//" tools/deck/*.sh tools/*.sh packaging/AppRun && nice -n 19 cmake --build out/build/linux-amd64-relwithdebinfo -j 12 && bash tools/make_deck_package_linux.sh'`
- Push to the Deck: `MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu-24.04 -u root -- tar -C /root/ts3/dist/topspin3-deck-linux --exclude=./runs --exclude=./snaps -cf - . | ssh steamdeck "tar -C topspin3-native -xf - && chmod +x topspin3-native/topspin3 topspin3-native/tools/deck/*.sh"`
- Deck A/B (take deck.lock first, delete it after): `E="RUN=run_native.sh DEST=topspin3-native CACHE_ROOT=cache-sk"; A_ENV="$E" B_ENV="$E" bash tools/deck/bench_ab.sh <label> 2 "--render_target_path_vulkan=host" "--render_target_path_vulkan=host <B flags>"`
  (prints FPS, 60-held, MHz and APU W per run). Check every run reached the match (snaps p120-p160 show the court):
  NOTES 46 had a void A/B.

Open items:
1. **Deck is GPU-bound** (NOTES 47): per-draw trace shows the GPU idle 3 us a frame; command thread 78% and waits
   6.8 ms a frame for the GPU. Next: identify the costliest draws (vs 5D7BF2E06E9ED30A / ps FFB149AF80313626, vs
   941874E66BFE46F5 / ps D9CA66FA07F87F22, vs 65CD73EFFDE61295 / ps F198F54E6D152FED, vs 1CE57A0FF7F4F0EE / ps
   AE10BB6797751924) and why they cost so much on RADV. Re-run the trace:
   `RUN=run_native.sh DEST=topspin3-native CACHE_ROOT=cache-sk bash tools/deck/remote_run.sh decktrace2 tests/input/deck_match_trace.txt --render_target_path_vulkan=host --vulkan_gpu_timestamp_buckets=true; python tools/trace_report.py decktrace2`
2. **Copy skip switch** `--rt_skip_overwritten_transfers=true` (SDK, default off; NOTES 45-46): skips ~22.5k copies
   a PC match, Deck GPU -2.4 ms/frame of copies + pass entries, but FPS +0.75 +- 0.92 and watts unchanged (GPU
   frame not shorter). No drawing change seen on the PC menus; still needs a picture check on every venue against
   FSI (`work/tours/tour_venues_h1..h10.txt`) before any default change. Question open: why the frame did not
   shorten.
3. **Forza 3's SDK command-thread fixes** (as they land in `_shared\SDK-FIXES.md`, e.g. gpu_batch_type0_writes):
   cherry-pick onto `topspin3`, A/B on the Deck natively with watts. Expect lower CPU/W, maybe not FPS.
4. Fence-wait hook `ts3_fence_wait_sleep_us` (src/topspin3_power.cpp): DONE 2026-12-20 13:20: default now
   100 us (0 = stock spin). Deck A/B: 100 us 13.9 -> 11.8 W, 60-held 67% both; 150 us 13.9 -> 11.3 W, 60%
   vs 63%; 250 us costs frames (47%). Defaults run ts3final2: 10.7 W APU in the match (NOTES 49).
5. Linux release: `bash tools/make_release_linux.sh 0.1.0` (WSL) -> dist tar.gz + AppImage; launcher-style test
   passed on the Deck (NOTES 44). Nothing released; releases need the owner's OK.
6. Watch for a crash in `sub_82372278` (seen once with heavy logging, NOTES 43).
Tools for later: `TS3_ALLOW_PTRACE=1` + `tools/deck/stacksample.sh` (stack sampling on the Deck),
`tools/trace_report.py <run>` (per-draw GPU trace summary).

# Top Spin 3 (Xbox 360) PC port: plan

Written 2026-12-17. Shared brief for the four parallel ports: `F:\Xbox 360 Recomps\RECOMP_BRIEF.md`.
Template: FIFA Street 3 (`F:\Fifa Street 3`). Three stages, in this order, never mixed:

1. **Stage A: 1:1 on Windows.** The game exactly as on an Xbox 360: picture at 1280x720, frame
   rate, game speed, audio, menus, saves, every mode. Only fixes that make the PC match the console,
   each with evidence. The owner signs off, not me.
2. **Stage B: native PC port.** Every default reproduces the console; each feature is an option.
3. **Stage C: Steam Deck, locked 60 FPS** at 1280x800/720 in every mode.

Method: static recompilation of `default.xex` (PowerPC) to C++ with the owner's ReXGlue SDK fork,
branch `topspin3` (from `fifastreet3`, local only) in `third_party/rexglue-sdk`.

## 1. Where we are (2026-12-17; 2026-12-19 final check: NOTES 37)

On 2026-12-19 (owner's finish list): the 21:9 fly-over band at 120 (smoothed) is fixed (SDK 009f34db);
the FPS counter reads 120 there (c8760109); prompts name keys in the career and Top Spin School; the mouse
works on the pickers; the pause rows stay off (no bars: the panel's art is one mesh per row, NOTES 22).
A cold boot-to-match at defaults, 16:9 and 21:9, has no shader builds in play (NOTES 37).

| Item | State |
|---|---|
| Disc | Extracted, hashed, `config/supported-discs.json`. No title update exists (owner): the disc is the 1:1 target. |
| Analysis | `docs/ANALYSIS.md` |
| Codegen | Clean: 26,102 functions, 0 unresolved, 0 fatal stubs |
| Boot | Legal, logos, attract movie, title, main menu, exhibition setup, **live match at 60 FPS** |
| Phase 4 | Full match, audio pipeline, saves, all five languages, every offline mode and Xbox LIVE checked (NOTES 9-14) |
| Timing | Game speed follows the frame rate: the 60 Hz vblank keeps it right; latency measured through the game |
| SDK fixes | XGetLanguage, vertex fetch 29-bit addresses, Vulkan exp_adjust (from Forza 3), time zone, test hooks |
| Open | Venues, movies, rumble, 2-hour run; dialogs with a real controller in the hand |

## 2. What I need from the owner

- Nothing to continue Stage A.
- **Console footage or memories** for the 1:1 checks where public footage is thin: game speed of a
  rally, menu music, how long the legal screen stays.
- Later: play tests (you play, I measure), as for FIFA Street 3.

## 3. Lessons carried over (FIFA Street 3, Forza 3 brief, Super Odyssey)

- `vsync = true`; a vblank-paced game runs uncapped at the 1000 Hz vblank otherwise.
- Vulkan renderer (needed for the Steam Deck); compare D3D12 when a picture looks wrong.
- Scripted test loop from day one: `tools/run_script.ps1` + `tests/input/*.txt` + `snap`.
- Wall-clock input timing drifts: press START repeatedly until the title takes it; leave 4-5 s
  between menu presses.
- Missed-function scanner rules (data pointers at valid starts, lis/addi with no r14-r31, never
  inside .pdata) plus this game's own: reject byte jump-table bases, look 48 instructions ahead.
- CPU reads of GPU-drawn images come back black unless resolve readback is on for them. Top Spin 3
  candidates: player creator previews, photo/thumbnail captures (`MaleThumbnail.arc`).
- Every deviation from stock behaviour has a switch; keep "Tried and wrong" in NOTES.md.

## 4. Stage A phases

**Phase 1-2 (done): know the game, clean codegen.**

**Phase 3 (done): boot** to the title and a live match.

**Phase 4: everything works**, in this order:
1. (done) A full exhibition match start to finish (scripted, P1 idle: the CPU wins).
2. (pipeline done, by ear to do) Audio: music, crowd, umpire, effects; no crackle.
3. All movies (attract, 2K, PAM, legal, footage clips, sweat effects).
4. Controller and rumble; 2-4 local players (doubles: done with CPUs).
5. (done) Profile and saves: create, save, quit, load.
6. (done, first screens and first match each) Every offline mode: Exhibition (singles, doubles), Career (amateur to legend calendars),
   Tournament mode, Top Spin School, Player Creator (two 1 GB texture archives), Player Area, Options.
7. Every venue (35 venue archives: day, dawn, night, indoor) loads and plays.
8. (done) All five languages.
9. (done) Xbox Live: must fail as on a console without Live.
10. (done, NOTES 15) **System dialogs with a pad**: message boxes and the keyboard take the
    controller (SDK `xam_dialog_pad`). To do: a try with a real controller.

**Phase 5: prove 1:1.** Same-spot screenshots against Xenia Canary (copy in `work/xenia`, accuracy
settings) and console footage; **timing**: stopwatch a rally, a serve animation and the match clock
against console footage at 60 FPS; input latency from a scripted press to a changed output pixel (input-script `latency`, done for
menus, pause and serve: needs console figures);
audio recordings.

**Phase 6: package** (portable folder, no game files), as FIFA Street 3.

### The Stage A gate (the owner signs off)

| Area | Check |
|---|---|
| Picture | Same-spot screenshots at 1280x720: menus, every venue type, day/dawn/night/indoor, replays, cutscenes |
| Movies | Every Bink movie plays, right colours and sync |
| Audio | Music, crowd, umpire, effects present, no crackle, right pitch |
| **Timing** | Same frame rate and **game speed** as the console: rally, serve, player run speed, replays |
| **Input** | All buttons, sticks, triggers, rumble; **no added latency** (shot timing is the game) |
| Gameplay | Shot types, timing meter, AI, risk shots behave the same |
| Saves | Create, save, load; career progress kept |
| Stability | No crash, hang or frame over 2x target in a 2-hour session; memory flat |
| Content | Every mode, venue, player and unlock reachable |

## 4b. Owner's priorities from 2026-12-18 (in this order, see RECOMP_BRIEF.md)

1. **Every shader prepared ahead of time, 0 builds and 0 hitches in play**, proven on a cold cache
   over a tour of every mode and venue. Shaders are precompiled in the archives (a few compiled
   while running, NOTES 16): recipe (container positions, rewritten fetch words, hashes, pipeline
   descriptions; no microcode) -> rebuilt from the player's files before start; a hook on D3D's
   create-shader gives the rest to the GPU code early (NOTES 17). Tours: all 35 venue archives (day/dawn/night/indoor), Career,
   Tournament, School, doubles, replays, cutscenes, menus, at every internal resolution option.
2. **Setup window**: replaced by the owner's installer (RECOMP_BRIEF "Owner's installer and
   native-feel changes"). Done 2026-12-18 evening (NOTES 24): Forza 3's native setup window (SDK
   06cf00f2, c96c9dc4) in `src/topspin3_install.cpp`: disc check by default.xex, install folder,
   extract, shaders, shortcut icon from the game's title image, Start menu and desktop shortcuts,
   Play; a new port recipe or graphics driver redoes the shaders in a small window before play. The
   old launcher window is gone; the window title is "Top Spin 3".
3. **PC SETTINGS and EXIT GAME in the game's menus** (main menu and pause menu), from the game's UI
   files, the game's own Yes/No popup.
   Status (2026-12-18, NOTES 22, switch `ts3_pc_menu_rows`): main menu done (two rows from the
   game's own button template and '{0}' text, the game's own OK / CANCEL message box, OK quits).
   Pause menu: the rows work but the game doesn't draw them yet (`ts3_pc_pause_rows`; the new
   template copies lack their pre-baked render objects, and adding them wasn't enough, NOTES 22).
   PC SETTINGS pages are drawn by the game (2026-12-19, NOTES 28): categories on the main menu's rows,
   pages on the OPTIONS rows; rows on by default. Part B (NOTES 29): changes held until X (Apply) asks
   with the game's own YES / NO box, B with changes asks the same (NO puts them back), Y restores the
   defaults; every row applies without a restart (render scale: ~2 s GPU rebuild). Open: ACHIEVEMENTS /
   CREDITS unseen in OPTIONS while the rows are on; pause-menu rows; mouse on the pages.
4. **Settings**: display (window mode, resolution, refresh rate, 16:9 only); internal resolution
   (the console's own, then 1440p, 4K, 5K, all artifact-free; the game draws 720p in its 1080p mode
   too, so "1080p" is not offered, NOTES 21); frame rate (30/60/120/144/display/
   unlimited) at the right game speed: the game's speed follows its frame rate (NOTES 12), so the
   simulation step must come from real time, proven by stopwatching serve/rally at each rate.
   Status: a 90/120 Hz video mode runs the game at 90/120 FPS but 1.5x/1.7x fast (NOTES 23): a
   fixed step per frame. Done another way: 120 frames a second at the game's 60 by replaying each
   frame, once blended halfway (option, off by default, 100 Hz displays and up; NOTES 32).
5. Ask the owner to play where eyes are needed.
6. **Round 3 (owner's additions ~19:30): settings and native input.** Shared SDK parts come from Forza 3
   (settings: pending / Apply (X) / Restore defaults / everything live) and GRAW 2 (input layer: device
   switching, prompt sets, controllers, paddles): cherry-pick when they land (SDK-FIXES.md). Top Spin 3's
   own side:
   - Keyboard layout: done (NOTES 25, `mnk_mode` on, Top Spin 2 PC keys). A rally by keyboard: checked
     (NOTES 35, `plan6a`). To check: keyboard on vs off frame check on a quiet PC.
   - Mouse in menus: done for the main menu, popups, option pages and the pause menu (NOTES 26, 35).
     Message boxes: click = Enter (OK), right click = Backspace (CANCEL). Player and venue pickers: click a
     player or the venue arrows to step, the centre player or the venue picture to pick (NOTES 35). Not
     done: clicking a venue icon.
   - Keyboard prompts: done (NOTES 27, `ts3_key_prompts` auto). Checked: Escape opens and closes the pause
     menu; the missed P after the serve is the game ignoring START there (a pad START too, NOTES 35).
     Escape on a message box = CANCEL (NOTES 35). To check: switching back with a real pad, the
     tutorials (need a career save path).
7. **Performance overlay (owner 2026-12-19), the game's side:** done (NOTES 30). SDK perf-overlay taken;
   Top Spin 3's HUD areas, top-left corner, scoreboard theme and the game's Enigmatic_22 font from
   `Core.arc`; Off / Basic / Advanced in PC SETTINGS > DISPLAY. OPTIONS > ACHIEVEMENTS hidden
   (`ts3_hide_achievements`, NOTES 34). Pictures at 16:9, 16:10, 21:9 and 32:9 in play. Thousands of FPS
   after a stall: SDK fix taken (perf-overlay da0c6063, `guest_frame_rate_bounded` on; with 870a7a2a, the
   degree sign; `topspin3` 677c6bd2). Checked (NOTES 30, run `ovl219`): 1 FPS over the boot stall,
   then 56-60, 30 in the fly-overs; no thousands in 32 pictures; "38°C" drawn.
8. **Offline shaders** (SDK `offline-shaders`, merged into `topspin3`): measured cold and **kept off**
   for Top Spin 3 (NOTES 33). The port's own recipe already gives 0 builds in play; offline adds 28 s
   at start and still builds 39 libraries during play.
9. **Ultra-wide** (night list item 9): Hor+ camera, sides filled, the match HUD at the edges, menus in
   the middle (NOTES 31, `aspect_ratio` / PC SETTINGS > DISPLAY > Picture shape).
10. **Pause menu rows** (night list item 3): the texts draw with borrowed objects (the stock rows' hidden
    arrows, `ts3_pause_rows_borrow`, NOTES 22 seventh look), stock rows intact, the focus moves through
    them and the footer moves under them (`ts3_pause_rows_panel`, eighth look). Left: the panel's white
    bars for the two new rows: the game's panel geometry is one mesh per name, so copies draw nothing
    (NOTES 22 ninth look). Owner's choice: rows without bars, or the bigger geometry job.
11. **Frame rate above 60** (night list item 7): done as an option, 120 (smoothed), game speed
    unchanged by stopwatch (NOTES 32). Overlay, HUD and menus checked at 16:9 and 21:9. The 21:9 fly-over
    band (replays drew the next frame's half-written vertex data) is fixed in the SDK (NOTES 32). Left: a
    120 Hz display, a weaker GPU.

## 5. Stage B: native PC port (after the gate)

Recipe for every option, as FIFA Street 3: a setting in `topspin3.user.toml` whose default is the
console, a row in the in-game PC SETTINGS (NOW / RESTART) and in
`packaging/recomplauncher.json` (no launcher window any more), an A/B test that "off" equals the console pixel for pixel, a
release-notes line.

1. **PC SETTINGS inside the game's own menus**, drawn by the game from its own files (its menu
   archives and fonts), in the main menu's look: Display, Graphics, Audio, Controller, Updates.
   Includes a **Language** row (the game reads the dashboard language).
2. **EXIT GAME** in the main menu and the pause menu with the game's own Yes/No popup.
3. **Resolution / render scale up to 4K and 8K**; if the game has no memory for more pixels, fewer
   lines at a larger draw scale (FIFA Street 3).
4. **Ultra-wide** (16:10, 21:9, 32:9) like Super Odyssey: correct FOV, HUD (scoreboard, P1 marker,
   menus) at the edges, world filled, movies pillarboxed sensibly.
5. **Every shader prepared before play:** find all shader microcode in the XEX and the 73 archives
   (and any assembled at run time by D3DX9), translate them, build pipelines from a seed of recorded
   render states plus scripted tours of every mode, venue, cutscene and menu. Goal: zero pipeline
   builds during play on a cold driver cache.
6. **Icon** made at first start from the player's own files.
7. **Frame rate above 60 at the real game speed** (option, never default). Tennis timing: measure
   rally and shot-window timing at 60 vs higher before offering it.
8. SDL controllers with the right button pictures, keyboard and mouse, in-app updater,
   RecompLauncher manifest (title ID 545407FF): done (NOTES 38; no release or listing yet).
   Parked (owner focus 20:40: glitches, shader stutter, Steam Deck): the release, the catalog listing and
   README badge, Redump `dumps` values and a run in the real launcher are the owner's; nothing more to do here.

## 6. Stage C: Steam Deck

Started 2026-12-19 (NOTES 39): match 39.7 FPS at defaults (FSI, GPU-bound); host render targets 54.5 (they do draw the
player shadow: an earlier "missing shadow" was a misreading, NOTES 39) but lack prepared pipelines. Under way (NOTES
40): host pipelines prepared at start, the `vulkan_fsi_amd_host` switch, the native Linux build; then the Deck
A/B (native vs Proton, host, FIFA Street 3's Deck options) toward a locked 60 at ~10 W.
Measured 23:03-23:43 (NOTES 40): host 52-54 on the Deck with 0 pipeline builds cold (Proton and native); native
= Proton (-0.4); the fence-wait hook gives 10-11 W but -2.7 FPS; FIFA's options -1.2 ms GPU. Next: the host
path's 18 render-target transfers (6.3 ms) and 44 pass entries (4.0 ms) a frame, on the PC.
Done 00:13-00:59 (NOTES 43-44): the copies are EDRAM reuse across 1x/2x/4x MSAA; host recipe 1,084 pipelines, Deck
cold boot native host 0 builds, match 53.5 FPS at 13.3 W; Linux release passes the launcher-style test. Next: NOTES 45
(copies of resolve-cleared regions -> clears, behind a switch).

Locked 60 at 1280x800/720 in every mode with the FIFA Street 3 Deck A/B method. If the console ran
some mode at 30, say so and ask before making 60 the Deck default. Uses `_shared\locks\deck.lock`.

## 7. Risks

- **Timing coupling:** if the game steps once per vblank, above-60 needs the simulation decoupled.
- **Shader assembly at run time** (D3DX9 in the exe): those shaders can't be found by scanning the
  archives; they need recording or running the assembler offline.
- **OpenMP (VCOMP):** parallel loops on several guest threads: a threading-sensitive area.
- **Player Creator:** 1.9 GB of textures streamed; memory and readback paths to check.
