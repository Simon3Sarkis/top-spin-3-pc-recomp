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

## 1. Where we are (2026-12-17)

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
2. **Setup window**: pick the ISO, check it (`supported-discs.json`), extract, prepare shaders with a
   progress bar, icon from the player's files, Launch. FIFA Street 3's launcher as the model.
3. **PC SETTINGS and EXIT GAME in the game's menus** (main menu and pause menu), from the game's UI
   files, the game's own Yes/No popup.
   Found (2026-12-18): the menus are RUI scenes compiled to Lua 5.0 bytecode (big-endian, doubles) in the archives, a
   `.sceneZ` (script) and `.sceneDataZ` (layout) per scene: `SMainMenu` and the `TButtonMainOption`
   button template in Exhibition.arc, `SInGame` (pause) in InGame, the Yes/No popup `SPopupSave` in
   Core.arc (the exe calls `$%s.InitPopUp("YESNO", "%s", %d)` / `PopUpResult`). 6700 Lua blocks in
   all (work/lua_blocks.txt). The exe has Lua's parser too (lundump header check `sub_82708480`,
   "binary string" `sub_82709370`), so the port can run its own Lua source (no game data) after a
   scene loads and add the two buttons with the scene's own template. `tools/lua50.py` lists a
   scene: SMainMenu has 8 fixed buttons (`Button1..8`, the 8 entries shown), handlers named
   `$SMainMenu.A6001` etc. wired by `SetControlAction` + `$TButton.ConfigureEvents`, texts set by
   `textCRC` (string ids); the Options page has `ButtonOption1,2,4..8` (no 3) and
   `ButtonAudioOption1..3`. The exe runs scene script as strings starting with `$`: scene activate
   (`sub_822DEF58`) formats `$%s.OnActivate` with the scene's name and hands it to `sub_822F1850`
   (with the context from `sub_822E4B68`); the Yes/No popup is `$%s.InitPopUp("YESNO", "%s", %d)`
   (`sub_827A2B18`) and its answer `$%s.PopUpResult`. RGui commands include `ChangeScene`,
   `PushScene`, `PopScene`, `SetControlAction`. Next: whether `sub_822F1850` runs any Lua after `$`
   (then the port's own Lua can add the buttons after `SMainMenu.OnActivate`), the layout entries in
   `SMainMenu.sceneDataZ`, and how a `textCRC` resolves.
4. **Settings**: display (window mode, resolution, refresh rate, 16:9 only); internal resolution
   (the console's own, then 1080p, 1440p, 4K, all artifact-free); frame rate (30/60/120/144/display/
   unlimited) at the right game speed: the game's speed follows its frame rate (NOTES 12), so the
   simulation step must come from real time, proven by stopwatching serve/rally at each rate.
5. Ask the owner to play where eyes are needed.

## 5. Stage B: native PC port (after the gate)

Recipe for every option, as FIFA Street 3: a setting in `topspin3.user.toml` whose default is the
console, a row in the in-game PC SETTINGS (NOW / RESTART), the same row in the launcher and in
`packaging/recomplauncher.json`, an A/B test that "off" equals the console pixel for pixel, a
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
   RecompLauncher manifest (title ID 545407FF).

## 6. Stage C: Steam Deck

Locked 60 at 1280x800/720 in every mode with the FIFA Street 3 Deck A/B method. If the console ran
some mode at 30, say so and ask before making 60 the Deck default. Uses `_shared\locks\deck.lock`.

## 7. Risks

- **Timing coupling:** if the game steps once per vblank, above-60 needs the simulation decoupled.
- **Shader assembly at run time** (D3DX9 in the exe): those shaders can't be found by scanning the
  archives; they need recording or running the assembler offline.
- **OpenMP (VCOMP):** parallel loops on several guest threads: a threading-sensitive area.
- **Player Creator:** 1.9 GB of textures streamed; memory and readback paths to check.
