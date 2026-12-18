# Top Spin 3 PC port (ReXGlue recompilation): notes

Plan and rules: [PLAN.md](PLAN.md). Facts about the disc and code: [docs/ANALYSIS.md](docs/ANALYSIS.md).
Stage A (1:1) is in progress.

## SDK changes (local branch `topspin3` in third_party/rexglue-sdk, on top of fifastreet3 b529aec1)

1. `d3a4b7cb` XAM: `XGetLanguage` returns the `user_language` setting (was English always).
2. `a354084e` GPU: vertex fetch addresses use 29 bits, as the console's GPU
   (`gpu_vfetch_physical_address`, default true; false = old behaviour).
3. `5d767865` Vulkan: texture exp_adjust from fetch constant word 3 (cherry-pick of Forza 3's `a3221785`).

Shared with the other sessions in `F:\Xbox 360 Recomps\_shared\SDK-FIXES.md`.

## Boot log

All runs: RTX 4090, Vulkan, FSI, 1x, 720p, `config/topspin3.runtime.toml`, test copy of the game in
`game/`, per-run user data in `work/userdata/<run>`.

1. **2026-12-17, first build, `boot1`** (`tests/input/boot_snaps.txt`, no input): runs 90 s, no
   crash, **no warning or error in the whole log**. Legal screen (5 s) -> 2K Sports movie -> PAM logo
   -> attract movie (Bink, clean picture) -> title "PRESS START BUTTON" at ~90 s. 60.0 FPS from the
   first movie on. The legal screen came back at 30 s and 50 s, between attract clips: to compare
   with the console (it may be the attract loop's own order).
2. **`explore1_fr`** (`explore_start.txt`, `--user_language=4`): START skips the intros; main menu
   at ~20 s. **French throughout** after SDK change 1 (legal text, MENU PRINCIPAL, CHOIX DU MODE,
   ASSIGNER MANETTES). No sign-in or profile prompt before the main menu. Exhibition -> single match
   -> controller assignment -> positions/CPU level -> player selection (Federer default) -> venue
   (Roland Garros).
3. **`match1`**: stayed on the title: the last START (17 s) came before the title took input, and A
   does nothing there. Scripts now press START every 3 s to 32 s.
4. **`match2`: first crash** at the match start: unregistered call to 0x8297C1B8 (lr 0x8289D0A4).
   0x8297C308 fills a table of 10 callback thunks with `lis`/`addi` pairs up to 26 instructions apart;
   the code-pointer scanner looked 16 ahead and missed 0x8297C1B8 and 0x8297C170. Scanner window
   48, both added to `config/topspin3_scanned.toml`.
5. **`match3`: a live match** (Federer v Federer, Roland Garros, 3 sets of 3 games): points, score,
   replays, player cards, "Break Point" banner. But **the court and the players were black**, and
   the log had 14,186 x "Failed to request vertex buffer at 0xC0100100 (size 131072)" + "Failed in
   backend". The game stores a CPU address (0xC0000000 physical mirror) in vertex fetch constants;
   the console's GPU only decodes 29 bits. SDK change 2.
6. **`match4`**: vertex errors gone, log clean, court and players still black.
   A/B (`match_quick.txt`, snap at 94 s): Vulkan FSI black, Vulkan host render targets black,
   **D3D12 correct** (`work/snaps/rt_compare.png`). Cause: the SPIR-V translator's texture exp_adjust
   from the wrong fetch constant word, already fixed by the Forza 3 session (SDK change 3).
7. **`vk_expadj`: Vulkan correct**: clay court, lines, players, shadows (`work/snaps/vk_expadj/094_m02.png`).
   Match at **60.0 FPS, worst frame 18 ms**; one 21 FPS window at the match start with a cold shader cache.
8. **`fullmatch1`: a full match start to finish** (`tests/input/full_match.txt`, P1 idle, A every
   5 s; Federer v Federer, Roland Garros, 3 sets of 3 games). Set statistics after each set,
   "Break Point", "Second Serve", "Match Point", match statistics at ~19:24 min of the run (snap
   m036), then a rematch from the continuing A presses. **No crash; not one warning or error in the
   21-minute log.** Sheet: `work/snaps/fullmatch1_grid.png`.
   Frame rate (not a measurement: Forza 3 and GRAW 2 were running at the same time, no perf lock):
   the gameplay camera ran 60.0 in nearly every window; close-ups between points, player intros,
   replays, the weather flyover and the statistics screens ran at **exactly 30.0**. A clean half rate
   by camera suggests the game itself presents those at 30 (to confirm alone under the perf lock and
   against console footage before calling it 1:1 or a bug). A few gameplay windows were 35-50 and
   one 17 FPS ("Match Point" banner): to re-measure alone.
   To check against the console: a bright triangle on the clay behind the net in the wide camera
   (m010, m016, m020; sunlight through a gap in the stands, or a lighting bug).
9. **Languages** (`tests/input/language_check.txt`, runs `lang_3`, `lang_5`, `lang_6`,
   `work/snaps/lang_compare.png`): German (HAUPTMENÜ, MODUS WÄHLEN), Spanish (MENÚ PRINCIPAL,
   SELECCIONAR MODO) and Italian (MENU PRINCIPALE, SELEZIONA MODALITÀ) menus. The legal screen is in
   English under German, and the Italian one names PEGI where French/Spanish name the ESRB: the
   game's own per-language legal files, probably; to confirm on a console set to German.

10. **Audio** (`audio1`, `match_quick.txt` with `--debug_audio_dump_raw`, `tools/raw2wav.py`,
    `work/audio/audio1_*.wav`): the game submits 5.1 audio continuously, 187.5 frames/s = real time,
    no underruns, no silence inserted (`--audio_stats`). Menu music in stereo (-25 dB RMS), 5.1 crowd
    from the match load on; the two full-scale transients at 90.1 s and 91.3 s are 6 ms damped
    oscillations (the ball bounced before the serve), not clicks; voice-like sound at 95 s. Gaps at
    7-13 s are the intro movies skipped by START. Still needs a listen (owner).
11. **Options and saves.** Options: audio volumes (menu FX, music, match), speed units, default
    camera, camera follow, default CPU level, achievements, credits (`opts1`). Career needs a created
    player. **Player Creator works** (models, 1 GB texture archives). Name entry opens the system
    keyboard; the SDK shows it as an ImGui text box over the game, which a pad can't use (console:
    on-screen keyboard; Stage B item) and test scripts can't type into: new SDK setting
    `xam_keyboard_test_text` answers it at once. **Save round trip works**: a created player saved
    to slot 1 (`B13E07DFF9AB6772/545407FF/00000001/PCM..._ENG_.../Save.bin`, 670 KB) is listed in
    Career in a new run from that save (`creator3` -> `career1`; starting save `work/saves/created_player`).
    "Last Saved" showed UTC (02:04 for 21:04 EST): the SDK answered every XCONFIG time zone setting
    with 0. Now the PC's time zone (`xconfig_time_zone_from_host`): 21:08 shown for a 21:08 save (`creator4`).
12. **Game speed and the 30 FPS cameras** (perf lock taken, but Forza 3 and GRAW 2 ran during both
    runs; `tests/input/set_timing.txt`, a snap every 5 s from the match start):

    | Run | vblank | frame rate | 1st set ends | match ends |
    |---|---|---|---|---|
    | `speed60` | 60 Hz (default) | 60 / 30 by camera | ~175 s | ~330 s |
    | `speed_novsync` | 1000 Hz (`--vsync=false`) | 70-210 uncapped | ~115 s | ~210 s |
    | `fullmatch1` (3 other games running) | 60 Hz | more drops | ~180 s | (3 sets) |

    - **The game's speed follows its frame rate**: uncapped it plays ~1.5x faster. 1:1 needs the 60 Hz
      vblank (`vsync = true`, as set). Frame rates above 60 (Stage B) need the simulation step
      decoupled from the frame. Drops to 35-50 FPS from other games' load did not visibly change the
      set length, so the step is probably not simply "one tick per frame" (to find in the code).
    - **30 FPS in close-ups is the game's own choice**: in `speed60` the 30.0 windows spend 24.1 ms of
      each 33 ms frame in the game's WAIT_REG_MEM (vs 10.6 ms of 16.7 at 60), with no time short of
      commands: the game waits two vblanks per frame there; the GPU work is ~6-9 ms either way.
      Close-ups between points, player intros, replays, statistics screens, the weather flyover.
      Expected to be the same on a console (to confirm with footage).

13. **Input latency, measured through the game** (new input-script command `latency`: time from the
    first input poll that saw the press to the first poll whose output frame changed at one pixel;
    display scan-out not included). `lat1` (GRAW and GRAW 2 running), `lat2` (Forza 3 and Knights
    Contract running); each value repeats within 2-5 ms:

    | What | Pixel | n | Result |
    |---|---|---|---|
    | Main menu, DOWN: highlight leaves EXHIBITION | 700,356 | 10 | 52-57 ms (about 3 frames) |
    | Main menu, UP: highlight returns | 700,356 | 10 | 85-88 ms (the highlight fades in) |
    | Match, START: pause menu box in place | 700,376 | 10 | 302-305 ms (box slides in) |
    | Pause menu, START: box gone | 700,376 | 10 | 185-190 ms |
    | Serve, B: the P1 tag hides (deuce side) | 706,446 | 5 | 389-419 ms (toss animation) |

    The 3 frames for the menu are a usual 360 figure. The others are the game's own animations, so
    they only mean something against console footage of the same moment (to do; needs the owner's
    capture). `tests/input/latency_probe.txt`, `tests/input/latency_match.txt`.

14. **Mode tour** (all with the created-player save where needed): Tournament mode (venue grid, settings,
    player select, bracket, save with a name, Tournament Center, match at Roland Garros:
    `tour_tournament2`); Top Spin School (intro pages, lesson menu, lesson court: `tour_school`);
    Player Area (load player list: `tour_area`); Career first match (amateur tie-break on grass,
    New Hampbridge College Court: `tour_career`); exhibition doubles with 3 CPUs (`tour_doubles2`).
    Only the usual start-up warnings in all of them.
    - **Xbox LIVE**: the game says the mode needs an Xbox LIVE-enabled profile and asks whether to
      sign in [YES | NO], as on a console without Live; either answer goes
      back to the main menu (`tour_live2`, `--headless=true` answers YES).
    - **System dialogs are drawn over the game** (ImGui), so the game-frame snaps don't show them. The
      SDK now logs each message box's text. They took mouse and keyboard only: with a pad alone the
      game waited for ever (first tournament run, `tour_area`). Fixed: entry 15.

15. **System dialogs with a controller** (SDK `xam_dialog_pad`, default on). While a message box or
    the keyboard is open the pad drives it and the game's pads read idle, as on a console.
    - Message box: d-pad/stick move, A presses, focus starts on the game's active button. B picks
      the last button. Answering B with "cancelled" (what the console docs describe) left the main
      menu dead after the Xbox LIVE question (`pad_cancel1`); with the last button it carries on
      (`pad_cancel3`, `pad_cancel4`). RIGHT + A = "NO" (`pad_msgbox2`, `pad_msgbox3`).
    - Keyboard: on-screen key grid. X delete, Y space, START done, B cancel. The game's default text is
      "----------" (11 characters max): X ten times, then "Ann" typed and returned (`pad_kb4`,
      `pad_kb5`); the game's own cursor didn't move meanwhile. B cancel: the game goes on.
    - Tested with input-script presses (they go to the dialog while it is open). Not yet with a real
      controller in the hand. The dialogs are small on a 1440p window (ImGui isn't scaled): Stage B.

16. **Shaders: where they come from, and a first start (2026-12-18).**
    - **Almost all are precompiled in the archives.** The 74 `.arc` files hold 4406 D3D shader
      containers (`.pso`, header 0x102A1100 pixel / 0x102A1101 vertex; 712 different microcodes,
      `tools/arc_shaders.py`). Of the 355 different shaders the game created on venue tour 1, 352 are
      among them; 3 it compiles from HLSL while it runs (the HLSL and an XML shader list are in
      `Core.arc`; the XDK compiler is in the exe, `sub_823A60E0`). D3D's clear/resolve shaders are in
      the exe (0x8209FFF8, 0x8209F9EC). (A first look said "none on disk": wrong byte order in my
      cache reader, see Tried and wrong.)
    - Every shader reaches D3D through `sub_8237D0E8` (D3D's create-shader from a container), at boot
      and while a match loads, seconds before its first draw. Container: [1] program block offset, [6]
      -> microcode offset in that block and size. Pixel shaders reach the GPU as stored; vertex shaders
      get 2-33 fetch words rewritten by D3D (vertex layout), always the same per layout.
    - `tools/arc.py` reads the archives: per stored file a `PAM-ZLB`/`PAM-NIL` block, BE words n, chunk
      size, last chunk size, total, 3 words, header size (40 + 4(2n-1)), n-1 chunk end offsets, n words;
      each 64 KB chunk its own zlib stream. `tools/shader_cache.py` reads the SDK store (raw guest bytes).
    - **Cold vs warm**, `match_quick.txt` (boot -> menus -> match start, 98 s), new `log_hitch_ms=40`
      (each frame over 40 ms), driver cache off (`__GL_SHADER_DISK_CACHE=0`), Forza 3 running:

      | run | cache | pipelines built while playing | held frames | frames over 40 ms |
      |---|---|---|---|---|
      | `cold2` | empty | 75 over 5 ms (5-18 ms each) | 18 | 13 (1144 ms): boot 100, intro 315/112/101 ... |
      | `warm2` | from `cold2` | 0 (107 built at start) | 0 | 8 (656 ms): all at the match load |

    - The warm run's long frames (60-134 ms, 72-76 s) come while the game-settings screen sits still
      and the venue loads: the game's own loading (and its HLSL compiles), not the GPU side. To compare
      with the console before calling them hitches.
    - Done (2026-12-18), entry 17: recipe + prepare from the player's files before start + a hook on
      `sub_8237D0E8` for the rest.
17. **Every shader before its first draw (2026-12-18).**
    - **Recipe** (`tools/make_shader_prep.py` -> `src/topspin3_shader_prep.inc`, no microcode): per
      shader the archive, block and offset of its container (or its address in default.xex), the
      words D3D rewrites in vertex shaders, both hashes; the pipeline descriptions the tours recorded,
      in first-use order. Tours: venues 0-39 in 5 chunks (`tests/input/tour_venues_1..5.txt`), plus
      the modes (`work/run_modes.sh`).
    - **At start** (`ts3::PrepareShaders`, before the cache loads): the shaders the cache lacks are
      read from the player's archives (only their blocks, through the game's file system; zlib chunks
      by stb), checked against both hashes and written to the cache; the missing pipelines appended.
      The SDK then builds them all at load. Checked offline: the block reader (`work/check_pam.py`,
      same steps) gets all 4406 stored containers back with matching hashes.
    - **While running**: the hook on `sub_8237D0E8` gives each created shader to the GPU code (SDK
      `PrepareGuestShader`), which builds the stored pipelines using it on the creation threads,
      before their first draw (the 3 compiled from HLSL, and any other game version).
    - **Setup window** (`src/topspin3_launcher.cpp`, the SDK's LauncherDialog): disc image picker, the
      check against config/supported-discs.json (default.xex size + SHA-1; others refused), "Build
      shaders" with a progress bar (this program again with `--build_shaders`, which runs the same
      preparation and builds every pipeline), Play. Play saves `launcher = false`: later starts go
      straight to the game (`--launcher=true` shows it again).
    - **Icon**: the title image (XDBF resource 2/0x8000, a 64x64 PNG) from the player's default.xex in
      memory, saved as topspin3_icon.png/.ico in their data folder and set on the window (SDL).

## Test loop

- Build: `.\devenv.bat cmake --build out/build/win-amd64-relwithdebinfo` (from the project folder).
  Codegen: `third_party\rexglue-sdk\out\win-amd64\rexgluerd.exe --force codegen topspin3_manifest.toml`.
- **Scripted runs**: `& .\tools\run_script.ps1 -Script tests\input\<x>.txt -Name <run> [-Save <folder>]
  [-GameArgs @('--gpu_backend=d3d12')]`. Fresh user data per run (`work/userdata/<run>`), shader cache
  `work/cache`, log copied to `work/runs/<run>.log`, `snap` frames in `work/snaps/<run>/`.
  It stops only the game it started, by process id.
- `python tools/grid.py <run> [cols]`: contact sheet `work/snaps/<run>_grid.png`.
- Scripts: `boot_snaps.txt` (no input), `explore_start.txt`, `explore_match.txt` (to a match and
  16 snaps), `match_quick.txt` (to a match, quits at ~98 s), `full_match.txt` (a whole match, A every 5 s).
- Route timing: START every 3 s from 5 s to 32 s (intros and title), then A every 4 s: Exhibition,
  Singles, assignment, positions, player 1, outfit, player 2, outfit, venue, game settings -> match ~84 s.
- After a GPU translator change, delete `work/cache` (translated shaders are cached).
- Main menu without timing guesses: `pressuntil START 1500 640 664 122 3 3 16 90000` (the menu's red
  footer); `python tools/explore.py <out.txt> <steps...>` writes such walks.
- Scripted runs that reach a system dialog: `--xam_keyboard_test_text=Name` (keyboard) and
  `--headless=true` (message boxes take their default button).
- `python tools/fps_by_snap.py <run>`: frame rate of the window around each snap.
- Audio: `--debug_audio_dump_raw=<path without spaces>`, then `python tools/raw2wav.py <raw> work/audio/<name>`
  and `python tools/audio_check.py <wav>`.
- Tools: `tools/xexinfo.py` (XEX header: IDs, version, libraries, imports), `tools/strs.py` (strings
  with addresses), `tools/ppcdis.py` (disassembly with .pdata starts), `scan_data_ptrs.py`,
  `scan_code_ptrs.py`, `pick_missed.py` (missed functions).

## Tried and wrong

- Looking for the cached shaders in the archives with the cache's words byte-swapped (my first
  `tools/shader_cache.py` read them little-endian and repacked them): 0 of 211 found, so "Top Spin 3
  compiles all its shaders at run time". Wrong: the cache keeps the guest's bytes as they are; with
  them, 352 of 355 are stored in the archives. Check a reader against a known pair before trusting a
  "not found".

- Pressing START at fixed times only (5-17 s) to pass the title: the title takes input later on some
  runs. Press it repeatedly through ~32 s; START does nothing on the main menu.
- Background `cmd //c "devenv.bat ..."` from a Bash task whose working folder had moved: "'devenv.bat'
  is not recognized". Use the full path or run it from PowerShell with `Set-Location` first.
- Taking the 16-instruction lis/addi window from FIFA Street 3: too short here (boot log 4).
