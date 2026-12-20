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
