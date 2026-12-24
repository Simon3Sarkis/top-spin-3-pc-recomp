# Top Spin 3 PC port (ReXGlue recompilation): notes

Plan and rules: [PLAN.md](PLAN.md). Facts about the disc and code: [docs/ANALYSIS.md](docs/ANALYSIS.md).
Stage A (1:1) is in progress.

## SDK changes (local branch `topspin3` in third_party/rexglue-sdk, on top of fifastreet3 b529aec1)

1. `d3a4b7cb` XAM: `XGetLanguage` returns the `user_language` setting (was English always).
2. `a354084e` GPU: vertex fetch addresses use 29 bits, as the console's GPU
   (`gpu_vfetch_physical_address`, default true; false = old behaviour).
3. `5d767865` Vulkan: texture exp_adjust from fetch constant word 3 (cherry-pick of Forza 3's `a3221785`).
4. Forza 3's settings commits (branch `settings-model`), cherry-picked clean (NOTES 29): `ebdd5a58`
   (= 645f8180, `RequestContextReset`), `5a048e1b` (= 9f207ebd, frame rate live), `1bff75b1` (= 53a5ff90,
   the settings model's pending changes / Apply / Revert / `NeedsRestart`).

Shared with the other sessions in `F:\Xbox 360 Recomps\_shared\SDK-FIXES.md`.

## Boot log

All runs: RTX 4090, Vulkan, FSI, 1x, 720p, `config/topspin3.runtime.toml`, test copy of the game in
`game/`, per-run user data in `work/userdata/<run>`.
Owner rule (2026-12-19): runs, shader builds, tours and measurements use the RTX 4090 only, never the
integrated Radeon 780M. Nothing here sets `vulkan_device`, and the SDK's automatic choice picks the
discrete card (`vulkan_provider.cpp`). All 257 run logs in `work/runs` so far name
`NVIDIA GeForce RTX 4090` (device 0; the Radeon is listed as device 1 and never used).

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
      set length, so the step is probably not simply "one tick per frame" (to find in the code). **Corrected in NOTES 56: a rally is one tick per frame.**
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
    - **Setup window** (replaced 2026-12-18 evening by the installer, entry 24) (`src/topspin3_launcher.cpp`, the SDK's LauncherDialog): disc image picker, the
      check against config/supported-discs.json (default.xex size + SHA-1; others refused), "Build
      shaders" with a progress bar (this program again with `--build_shaders`, which runs the same
      preparation and builds every pipeline), Play. Play saves `launcher = false`: later starts go
      straight to the game (`--launcher=true` shows it again).
    - **Icon**: the title image (XDBF resource 2/0x8000, a 64x64 PNG) from the player's default.xex in
      memory, saved as topspin3_icon.png/.ico in their data folder and set on the window (SDL).
    - **Setup test** (2026-12-18 03:25, copy of the build in work/bin/setup, the ISO picked through
      `--game_data_root`, empty data and cache folders, driver cache off, `launcher_autoplay_ms`; Forza 3
      and GRAW 2 running): check passed; the build step rebuilt 701 shaders + 756 pipeline descriptions
      from the ISO in 35 ms and built 755 pipelines in 13.1 s (progress 755 of 755), icon saved, marker
      written; LAUNCH then started the game, which loaded them in 246 ms. `launcher = false` saved;
      the second start went straight to the game.
    - **Cold proof, full tour** (`pf_*`, 2026-12-18 03:31-05:35; build b7094ea + setup flow, recipe
      703 shaders / 756 pipelines; each run from an empty shader cache, driver cache off
      (`__GL_SHADER_DISK_CACHE=0`), `--log_first_use_pipelines --log_hitch_ms=34`; other games running,
      written per run in `work/runs/pf_*.others.txt`: Forza 3, GRAW, GRAW 2, Knights Contract, 1-3 at a
      time). Hitch = a frame over twice the frame time the game runs at there (`tools/proof_report.py`;
      frames of the game's own 30 FPS, two vblanks spent waiting, left out):

      | run | content | first-use builds | held frames | hitches (sum) |
      |---|---|---|---|---|
      | pf_v1..v5 | venues 0-39, 5 x ~22 min | 11, 1, 12, 17, 2 | 5, 1, 5, 3, 2 | 95, 116, 141, 120, 73 (9.4, 11.7, 12.8, 11.7, 6.9 s) |
      | pf_m1..m6 | tournament, school, area, career, doubles, creator | 1 each | 1 each | 21, 9, 2, 13, 18, 16 |
      | before (tv1-tv5, no recipe) | venues | 181, 242, 112, 207, 277 | 27, 25, 25, 26, 31 | |

      48 first-use builds over the whole tour (11 are the boot frame, below; the rest are vertex layout
      or state combinations the recording tours hadn't met), against 1019 before. Not 0 yet.
    - **Second cold round** (`pg_*`, 05:35-07:35, recipe 736/792 with round 1's caches; others per
      run in `work/runs/pg_*.others.txt`: v1 GRAW 2 + Knights Contract, v2 GRAW + GRAW 2 + six Knights
      Contract processes, v3 and v5 none, v4 and m1-m6 only the previous Top Spin 3 run still closing):
      first-use builds besides the boot frame **2 in 11 runs** (v1 1, v3 1; round 1: 37), held frames
      the same. Venue chunks with no other game: 42, 29, 30 hitches, worst 119-131 ms, all "no
      commands" (the game loading). v2's 1.3-1.8 s frames are waits on the GPU fence while eight
      other game processes shared the GPU. Recipe now 738 shaders / 794 pipelines with those 2.
    - **Boot frame fixed** (SDK `ConfigurePipeline`): the game compiles its font shaders 50 ms before
      their first draw, with no submission ending in between, so the waiting pipeline was never
      queued. A draw that misses now processes shaders given since the last submission first, and
      finishes that build. Cold test `ph_m2`, `ph_m3` (07:37, no other game): 0 first-use builds, 0
      held frames; the first frame waited 4.4 ms, before anything is on screen.
    - **Third cold round** (`xps_*`, 2026-12-18 08:39-10:43; build `fix` = SDK a7732d47 with the flash
      and triangle fixes, recipe 738/794; empty shader cache per run, driver cache off): **0 first-use
      pipeline builds and 0 held frames in all 11 chunks.** Hitches (`tools/proof_report.py`): v1-v5
      63, 74, 48, 49, 37 (worst 275, 282, 180, 236, 127 ms); m1-m6 11, 4, 1, 8, 9, 6 (worst 84-135 ms);
      all but a few are "no commands" (the game loading), the rest the game's WAIT_REG_MEM. Others
      running (`work/runs/xps_*.others.txt`, plus mine): v1 next to my 3x tour, v2-v4 next to the 3x,
      4x and 2x tours and pause-menu tests (one or two other Top Spin 3 processes), v5 from 10:08 next
      to two pause tests until ~10:25, m1-m6 alone (only the previous chunk's process closing). The
      v1 log's one "[first use] early pipeline not ready ... 5.0 ms" is the boot frame, before
      anything is on screen.
    - **Hitches that are not shaders**, whole tour (`work/pf_all_hitches.txt`), by place and by where the
      frame's time went:

      | place | frames | time | mostly |
      |---|---|---|---|
      | match load (after GAME SETTINGS) | 212 | 23.4 s | no commands (the game loading, its CPU) |
      | match end and exit to the menus | 189 | 16.3 s | submit (94), no commands (64) |
      | in play | 123 | 10.9 s | submit (78): the driver blocking in vkQueueSubmit 30-170 ms |
      | boot | 35 | 2.6 s | no commands |
      | mode menus | ~60 | 5 s | no commands |

      The submit stalls (and one 1.3 s wait on the GPU fence at venue 13) came while other games shared
      the GPU; the recording tours with Forza 3 alone had 9 such frames in play per chunk. They need the
      run alone to judge. "No commands" frames are the game's own loading: to compare with the console
      (does it show a still screen there too?) before calling them ours.
    - **Coverage grows per run**: the tours aren't deterministic (rallies, cuts, celebrations), and
      vertex shaders come in one variant per vertex layout D3D writes in. Cold proof runs with the
      703/756 recipe met 11, 1 and 12 new pipelines in venue chunks 1-3; their caches added 20 shaders
      and 20 pipelines (`make_shader_prep.py` now takes caches without a dump and finds every source
      in the archives). Idea for the rest: when a new layout variant of a known vertex shader
      appears, build it with the render states its sibling variants use.
    - **Left on a first start**: the boot's first frame draws with 2 shaders the game compiles from
      HLSL (vs C33871A8CFA8967A, ps A8D1E41B3FBB2D15) a moment before: their pipeline is built then and
      that frame is held (nothing is on screen yet). The shaders the game compiles are HLSL text in
      default.xex, compiled through D3DX (`sub_8237E530` -> `sub_823A60E0`): the font shaders
      (`sub_82755580`, "FontVertexShader"/"FontPixelShader", vs/ps 2.0, at boot), skid marks
      (`sub_828ED5F8`) and a colour matrix (`sub_82320A18`). Fix idea: have the setup step run the
      game's own compiler on that text (guest code, before the game starts).

18. **Frame rate: where the game steps (2026-12-18, probe).** `ts3_probe_calls` counts calls per
    second of candidate functions (`src/topspin3_probe.cpp`). `match_quick`, Forza 3 + other games
    running: `sub_82203288` runs once per frame (`probe60`: 60.0/s; 33.5/s in a part the game runs at
    30; `probeun`, vsync off: 132-136/s at 126-147 FPS), so it is the frame's update. `sub_8221FF58`
    runs twice per frame and calls a virtual method (+0x6C) with a constant 1/60 s (float pool
    0x820DF7CC): a fixed step per frame, which is why uncapped runs fast (NOTES 12). Its vtable
    (0x820CA068, built in `sub_8221FDE0`) sits with the animation engine's strings
    (`MotionPlanningEngine`, `AnimationDB:/`, Havok `.hkx`): the two players' animation, 1/60 s a
    frame. Next: the ball and the match clock, and whether they step the same way.

19. **Intro movies flashing (owner's report, 2026-12-18).** The boot movies flashed single frames of
    the legal screen, more and more often after the first movie change. Measured through the game
    (`tests/input/boot_quiet.txt`, 35 s, `present_capture_interval_ms=100`, other games running):
    `flash1` 118 one-frame jumps, 65 frames showing the legal screen after 13.5 s. Cause: Bink decodes
    into two sets of Y/U/V textures (set B: Y 0C13A000 1280x720, U 0C0F6000, V 0C0B2000). At a movie
    change the game frees set B's memory (E heap, EC139000+E1000) while the GPU thread, a frame
    behind, still uploads set B for its last draw. The write watch skips freed pages ("not
    accessible", traced with the new `debug_watch_physical`), yet the upload marks them valid. The
    game allocates the same addresses again and writes the next movie into them: no fault, so set B
    keeps the legal screen on every other frame. Fix (SDK, `invalidate_gpu_caches_on_alloc`, default
    on): a physical allocation tells the GPU caches its range holds new data. `flash9`: 9 jumps, all
    real (fades, cuts, dark scenes, checked by eye), 2 legal-screen frames (the real legal screen).
20. **Huge triangles on clay (owner's report "a vortex", 2026-12-18).** A dark wedge from the left
    and a bright one near the net at Roland Garros in play (`v00_play` in every run: tv1, pf_v1,
    pg_v1), and white wedges on every clay venue (`pg_v2` v10, v11, v12). Found by skipping draws:
    the skid marks, vs 428BA1F021FD9640 with ps 60828BDB4E64BFC9 (additive) and 22A14866E8C100F2
    (darkening), quad lists, not indexed. Their vertices sit at physical 00100100, rewritten by the
    game before each of its 3-4 skid draws a frame. The game writes them through the 0x7F100000
    window after `KeLockL2` (XPS, the console's cache-locked geometry). That window is physical
    memory too, but the GPU caches' write watch covers only the A/C/E windows: the range was watched
    once at boot and never invalidated (`debug_watch_physical=00100000:4000`, run `tri14`), so the
    GPU kept drawing boot-time data as skid quads. Fix (SDK, `gpu_reupload_xps_window`, default on):
    vertex and index data below 16 MB physical are taken as written and uploaded at every draw
    (only the vertices the draw reads). Also, the Vulkan backend skipped the upload request for a
    vertex buffer whose address and size had not changed, so a buffer rewritten in place kept old
    data; `vulkan_vertex_buffer_skip_same_range` (default off now, on = stock) and a log line count
    draws it would have hit (none seen at Roland Garros). `tri15`: no triangles (picture
    `work/snaps/tri15_cmp.png`, before/after).
21. **Internal resolution: what "1080p" is, and 4K (2026-12-18).** With the console's 1080p video
    mode the game still draws 1280x720 (run `res1080`: frontbuffer 1280x720, 60 FPS); the console's
    scaler did the rest. So the setup window no longer offers "1920 x 1080" for this game (SDK cvar
    `game_has_1080p_mode`, false in `config/topspin3.runtime.toml`); the real choices are 1280 x 720
    times the render scale: 1x, 2x (2560 x 1440), 3x (3840 x 2160), 4x (5120 x 2880). 3x tour
    (`s3_v1`, `tour_venues_1.txt`, build `menu`, 8 venues, cold tour chunks v2-m6 running next to it):
    snaps 3840x2160, frame rate the same as 1x (`xps_v1`: 527 of 710 seconds at 58+ FPS, 120 under
    45 in loads; `s3_v1`: 426 of 620 and 121, where the game runs at 30 in menus and cut scenes).
    Where both runs reached the same place (v05_match, v03_stats) the pictures match: HUD, lines,
    shadows and players are sharper, no seams at the edges (edge-row brightness within the
    texture's own variation, banner checked by eye), no wedges, no shifted HUD. Some snaps reached
    other venues at 3x because the menus' load timing differs, so a same-spot check needs `pressuntil`
    waits rather than fixed times. Same tour at 2x (`s2_v1`, 2560x1440: 438 of 620 s at 58+ FPS)
    and 4x (`s4_v1`, 5120x2880: 129 at 58+, 410 at 45-58, 170 under 45: GPU-bound at 4x with two
    other Top Spin 3 runs going): where the runs met the same spot (v05_match: 2x vs 3x 0.6, 4x vs 3x
    0.4 mean grey-level difference), the pictures match, no seams, no shifted HUD, no wedges
    (`work/snaps/s4_sheet.png`, `s2_vs_s3.png`). The 1x run differs there by 6-7 only from timing.
22. **PC SETTINGS and EXIT GAME rows in the game's own menus (2026-12-18, `ts3_pc_menu_rows`,
    default off = console).** Built from the game's UI files at load time (`src/topspin3_menu.cpp`):
    the last stock row is copied in the layout chunk's ControlData (new ids after the stock ones, in
    tree order; new nodes as that row's children so they slide, fade and hide with it; later nodes
    renumbered) and in the scene's control table; the text uses the game's '{0}' string (id
    250728533). EXIT GAME asks with the game's own message box, the title and question
    SEPlayerSelect's exit popup uses, OK / CANCEL; OK closes the window as the SDK's quit does.
    PC SETTINGS opens the SDK's settings pages (an overlay for now).
    - Main menu (`SMainMenu`, under OPTIONS), builds `menu3`..`menu6`: ten rows spaced to the old
      height (`rows5`, `rows7`, `pause4/036_menu`), Up/Down wrap, CANCEL keeps the menu (`rows9`),
      OK quits (`rows12`: "ts3:quit", window closed), the rows dim with the menu under the mode popup
      (`pause4/040_mode`).
    - Pause menu (`SInGame`, under EXIT MATCH, own switch `ts3_pc_pause_rows`, off): the rows exist
      and work (`pause4`: Lua probe shows the ids and the Up/Down chain; EXIT GAME's popup shows over
      the pause menu, CANCEL answer 1371193412; PC SETTINGS fires) but the game never draws them.
      Checked, builds `menu6`/`menu7`: the control objects (C userdata, properties from the exe's
      RGuiNode list: `visibility`, `translateX/Y`...) read the same for stock and new rows
      (visibility true); moving EXIT MATCH at run time moves its text (`pause12`), moving the new
      rows onto the panel shows nothing; Color or plain Node rows (`pause13`), EXIT MATCH's own text
      id (`pause14`): nothing. Hiding the panel group in the layout works (`pausel1`), moving the
      B / START line in the layout doesn't (animated). The white bars are panel meshes, so the rows
      would need bar copies too. Calling the template's OnActivate for the new rows took the focus
      to them (`pause3`). The game does build them: `sub_82313BD8` (RGuiTemplateNode load: reads
      TemplateName and ChangedAttributes, then makes the instance; traced with `ts3_lua_trace`, run
      `tmpl1`, build `menu8`) runs 7 times for SInGame (5 stock + the 2 new), all returning 1. So
      the rows are in the scene graph and still not drawn.
    - Second look (2026-12-18 late morning, build `menu9`, runs `dump3`, `tree1`-`tree7`, `stats1`,
      `clip1`-`clip2`, `prow1`-`prow2`, `draws1`-`draws3`):
      - The node objects (control userdata +0x10 = node; first child +0x14, next sibling +0x18)
        link right: EXIT MATCH's template node, then the two new row nodes, each with its template
        copy; positions as set. The copies' nodes match a stock copy except state flags and one
        field per text node: +0x68, the text's render object, is 0 in the copies.
      - Cause of that 0: every scene's text and picture objects are pre-baked in a pack, one per node
        of each template copy, looked up by CRC("Crc%X" of CRC("<template>_<n>_<node>"))
        (`sub_82814E10` makes the key, `sub_82811E28` searches the pack). SInGame's pack has exactly
        59 objects, one per stock node (`tree6`: keys `TIGSettingButton_8_BouttonText` and up are
        missing). The main menu's pack lacks the new rows' objects too (`TButton_20_*`), and those
        rows draw anyway, so it is not the whole story.
      - Cloning the missing objects from a stock copy and renaming them (`prow2`): the pause rows
        still don't show, and the full clone (pictures too) crashed on the next menu move (call
        through a null vtable entry, lr 0x821232D4). Cloning only the row texts (`clip2`): no crash,
        still nothing. Removed.
      - The panel doesn't clip: EXIT MATCH moved 60 units down at run time draws on the court below
        the panel (`clip2/p4`), while the new row moved onto the court shows nothing.
      - The game visits the new rows' text every frame: the text draw method `sub_822F6D60` runs as
        often for their BouttonText nodes as for EXIT MATCH's (`stats1`, about 520 calls each). So the
        draw is reached and makes nothing visible; where it drops out is still open (next: log that
        function's early-outs for one stock and one new node; the draw log `debug_log_draws_ps` can
        be switched on by the input script's `set`, but at 1000 draws a frame it overruns the log).
      - The draw context (`sub_822F6D60`'s r4, Lua `print("ts3:watch <hex text node>")`, run
        `watch1`): the matrix is right for the new rows (scale 0.344, 23 units under EXIT MATCH),
        but fields the stock row has are unset: +0x6C 0x2D0 and +0x74 0x500 (720 and 1280), +0x7C
        1.0, +0xA4 a pointer, against 0, stack leftovers, 0x00001000 and 0. The new rows sit one
        node level deeper (the row node over the template copy), so their context is one stack
        frame deeper. Copying the fields from the last good context into any text draw that lacks
        them (`ctx1`) changed other text (the CPU1 tag) and still showed no rows: removed. Putting
        the template copies straight under EXIT MATCH's node like the stock one (no row node, +2
        nodes, controls on the template node, `flat1`): the game stops while the match loads (log
        ends at 76 s, no error): reverted. Next: find what builds the context's +0x6C..+0xA4 (the
        caller of the node's draw slot) and why a row node in between loses it.
      - Research switches left in (`ts3_lua_trace` only): the key log, `ts3:watch`, and Lua `print("ts3:dump
        <label> <hex>")` / `print("ts3:tree <label> <hex>")` memory dumps.
    - Third look (2026-12-19 07:30, build `wide1`, run `pshare1`, research switch `ts3_pause_rows_share`): the
      keys are numbered per node name, in creation order (two BouttonText nodes a copy). SInGame's pack
      has 4 TIGSettingButton copies (Button3-6), all shown, so the two new copies (4, 5) find nothing.
      Giving them copies 0 and 1's keys, the new rows **draw**: "PC SETTINGS" and "EXIT GAME" under EXIT
      MATCH (`pshare1/pause1`). But the objects are then shared: RESUME's row loses its text and DEFAULT
      CAMERA shows only "TV", and the new rows have no white bars and a stray "SETTING" value text. So the
      draw itself works and only the objects are missing. The fix is objects of their own (a copy of a stock
      copy's text objects, answered for the new keys in the pack search `sub_82811E28`), plus the bars.
      The switch stays off.
    - Fourth look (2026-12-19 09:50, research switch `ts3_pause_rows_own`, off): objects of their own.
      `sub_82811E28` (manager, key) returns the pack's object for CRC(key) or 0. For a new row's key
      it now answers a copy of copy 0 / 1's object for the same node (in system heap memory; 544
      bytes for BouttonText / ButtonA, 432 for Selector2, sized to the next object in the pack).
      - `pown1` (build `interp3`, `pause_probe.txt`): the 8 copies are made, and the stock rows keep
        their texts (RESUME MATCH, CAMERA TV, CAMERA FOLLOW YES, EXIT MATCH; `pause1`), unlike `pshare1`.
        The two new rows still draw nothing.
      - The objects start 3F800000 0 0 0 0 3F800000 (a matrix). 4 fields per object hold offsets
        from themselves to elsewhere in the pack. `pown2` moves them so the copy points at the same data:
        no change. So the draw needs more than the object: likely something kept per pack object
        (an index or a built picture), not reached from the object itself.
      - Next: find who reads the object returned by `sub_82814E10` / `sub_82811E28` for drawing (a
        write watch on the copy), or make the rows another way (a second SInGame list).
      - `pown3` (build `pown3`, 2026-12-19 11:28): copies taken at the stock object's first lookup,
        before the game claims it (0 "no first-lookup copy" warnings). Stock rows fine, new rows absent:
        the claim was not it.
    - Fifth look (2026-12-19 12:00, research switch `ts3_pause_rows_swap`, off; build `esc1`, run
      `pswap1`): the other way round. Stock copies 0 / 1 get the heap copies and the new rows 4 / 5 get
      the pack's own objects (16 swaps logged). `pause1`: rows 1-2 (RESUME MATCH, CAMERA) lose their
      texts (the TV value stays), and **PC SETTINGS and EXIT GAME draw**, with "SETTING" (the template's
      value text) in the value column, at rows 5 and 6, under the panel (it stays 4 rows tall, no white
      bars). So a pack object draws wherever it is used, and a copy outside the pack never does: the draw
      goes through the pack (its entry table or the 36-byte records at pack+24), not through the object
      the lookup hands out.
    - Sixth look (12:14, research switch `ts3_pause_rows_table`, off; build `esc3`, run `ptab1`): the
      copies added to the entry table. The table (59 entries) moves to heap memory with room for more
      (entries are offsets from themselves) and the 8 copies become entries 59-66 with their sources' types
      (ED7E778D, 142F399B). 1.5 s later the game reads guest 0x40FD6C74 and stops (access violations in
      sub_823653D0 / sub_82379940, no pause picture). So the table's place or length is assumed elsewhere
      (pack+24's records, or offsets from the pack). **Tried and wrong**: kept off.
    - Where it stands: the two rows work (focus, popups, quit) and draw only with pack objects, which the
      stock rows need themselves. Left to try: give the new rows the pack objects of a template copy the
      pause menu never shows (as `ts3_pc_rows_keys` did for OPTIONS, NOTES 34), or build a pack with the
      rows baked in (the game's own pack format, from `Core.arc`).
    - Seventh look (2026-12-19 14:04, research switch `ts3_pause_rows_borrow`, off; build `pick1`, run `pborrow1`):
      borrowed objects. SInGame's pack has objects only for its 4 rows, but every row carries left / right
      arrows (TArrowsLeftRight) and RESUME MATCH's and EXIT MATCH's are never shown. The new rows' labels
      take those (`TArrowsLeftRight_0_LeftArrow` for PC SETTINGS, `_3_LeftArrow` for EXIT GAME, both text
      objects, type ED7E778D), their value texts none, their focus mark and bar EXIT MATCH's (only one row
      has the focus). `pause1`: **RESUME MATCH, CAMERA TV, CAMERA FOLLOW YES, EXIT MATCH all keep their texts,
      and PC SETTINGS and EXIT GAME draw** in the right places, no "SETTING". Left: the panel and its white
      bars still end at EXIT MATCH (the bars are the scene's own meshes, SInGame_0_MapInGame*), so the new
      rows sit on the court under the panel and the "START RESUME  B BACK" line crosses PC SETTINGS.
      Next: two more bars and the panel / footer moved down in the layout.
    - Eighth look (2026-12-19 15:38-16:27, research switch `ts3_pause_rows_panel`, off, with
      `ts3_pause_rows_panel_corners`; builds `panel1`, `panel2`, `tests/input/pause_rows_nav.txt`): the panel.
      Each new row's node gets a frame node in the panel's own frame (group2, (22.186, 14.986) from the row)
      holding a copy of EXIT MATCH's bar (MapInGame16, its exact positioning), and EXIT GAME's frame the
      corner pieces (MapInGame13, 12, 7) with the originals hidden. Node numbers stay depth-first (11 new
      nodes, ControlData shifted to match). `panel1` (frame before the template): **the game stopped** as the
      pause scene was built (frame stats and the script stop at 15:38:50). Template first (`panel2` without
      corners, `panel3` with): no stop. **The B / START line now sits under EXIT GAME** (its text node moved;
      its own node keeps the stock place, something else sets it). Down x4 -> PC SETTINGS, Down -> EXIT GAME,
      Down -> RESUME MATCH (round). **But the copied meshes don't draw** (no bars under the new rows; in
      `panel3` the originals hide and the copies don't show): a mesh under a row's node is not drawn, or not
      bound. Next: the copies in group2 itself (every later node renumbered), or the bars' look from a
      template the row already draws.
    - Ninth look (17:27-17:47, builds `panel4`, `panel5`): the copies named as the originals (`panel4`), then
      in group2 itself, inside two frame nodes one and two rows lower, every node after 17 renumbered
      (`panel5`, ControlData to match): **still nothing drawn**, the hidden originals hide, nothing stops. The
      scene's Lua has only shaders per mesh name (`SceneData.Model.Meshes.<name>`); the geometry is in a
      binary part of the archive (680 KB, `MapInGame16` named once): one mesh per name, bound to one node.
      A copied node has no geometry of its own. So bars need new geometry built into that resource in
      memory (research), or the rows go without bars. Owner's choice (MORNING).
    - Tenth look (18:35, build `panel6`, run `plog1`, `ts3_pause_pack_log`): every key the pause pack is
      asked for is a text (type ED7E778D) or a focus mark (142F399B): `TIGSettingButton_*`, `TTextLeft_*`,
      `TArrowsLeftRight_*`, `SInGame_0_BackButtonText`. No mesh node, stock or copied, is looked up there, so
      bars can't be borrowed as the labels were: the meshes come from the compiled scene by name. Stopped
      here (owner's day list: no broad research); the rows stay off by default.
    - The same cause emptied OPTIONS' ACHIEVEMENTS / CREDITS in the main menu (NOTES 28): fixed there by
      giving the new rows the objects of two Xbox LIVE sub-rows the PC build never shows (`ts3_pc_rows_keys`,
      NOTES 34).
    - PC SETTINGS pages drawn by the game (not started; groundwork 2026-12-18, run `opts3`, build
      `menu9`): the game's OPTIONS page is not a scene of its own but a second row set inside
      SMainMenu (OPTIONS' A action is `$SMainMenu.A6234`). Rows `ButtonOption1`-`8` (no 3): 1 AUDIO
      OPTIONS (opens `ButtonAudioOption1`-`3`), 2 SPEED UNITS, 4 DEFAULT CAMERA, 5 CAMERA FOLLOW,
      6 DEFAULT CPU LEVEL (each: `LeftArrow`, `RightArrow`, `ValueList`, `loopInteraction`), 7
      ACHIEVEMENTS and 8 CREDITS (`Interaction`). The row labels are not controls; the values are
      list items. Plan, which reuses nodes the game already draws (so the pause rows' problem
      can't hit it): PC SETTINGS runs OPTIONS' action with a "PC" flag; on that flag the four
      value rows (and AUDIO OPTIONS as a fifth) are relabelled through label controls added to
      ControlData as for the menu rows, their list item text is rewritten with `SetTextValue` on
      each Left/Right (handled in C++: window mode, resolution, refresh rate, internal
      resolution, frame rate, saved to `topspin3.toml`, "restart" where the SDK needs one), and B
      puts the stock labels back. Several hours with tests.
    - Test scripts: a `pressuntil` followed by `+N` lines times them from its start, not from the
      match; give the next line a gap long enough for the menu's opening (`+6000`).

23. **Frame rate above 60: what sets the game's speed (2026-12-18, build `menu9`).** The SDK can
    give the game a 90 or 120 Hz video mode (`video_mode_refresh_rate`), and the game then waits
    for that vblank and runs at that rate (`hz90`: 90 FPS most of the match, `hz120`: 93-120;
    `set_timing.txt`, both runs side by side on an otherwise idle PC). Scoreboard every 20 s
    against `speed60` (`work/scorestrip3.py`, `work/snaps/hz_strip.png`): at 80 s `speed60` is at 1-0
    in games, `hz90` 2-0, `hz120` 2-0 30; `hz120` reaches 3-1 at ~140 s, `speed60` at ~240 s.
    **The game steps a fixed amount per frame and does not read the refresh rate** (corrected in NOTES 56: there is no catch-up when a frame runs long): 1.5x at 90,
    ~1.7x at 120 (menus and loading don't scale). With NOTES 12 (no slowdown at 35-50 FPS) the
    likely shape is "at least one 1/60 step per frame, more when a frame runs long". The
    animation's 1/60 constant is one of several (Tried and wrong). So a frame rate above 60 at the
    right speed needs the simulation kept at 60 steps a second and in-between frames drawn from
    interpolated state (camera, players, ball): an engine rework, not a setting. Until then 60 Hz
    stays (as the console). Not offered.

24. **Installer and native feel (owner's six items, 2026-12-18 evening; build `setup_src` = main
    6f839ed, SDK c96c9dc4).** Forza 3's native setup window, not a new one: SDK commits 31ea1399 and
    5d4a28e7 cherry-picked onto `topspin3` as 06cf00f2 and c96c9dc4 (no conflicts). Game side:
    `src/topspin3_install.cpp` (Forza's `forza3_install.cpp` as the model), called from
    `OnConfigurePaths` before the game's window exists.
    - **Removed:** the old launcher / configuration window (the SDK's LauncherDialog before the game,
      with its resolution choices) and its `launcher` switch. PC SETTINGS in the main menu still opens
      the SDK's settings overlay (NOTES 22) for now.
    - **Window title:** `GetWindowTitle()` = "Top Spin 3", nothing else.
    - **Disc check:** default.xex size and SHA-1 (`CheckGame`, unchanged), so any dump of the same disc
      passes. The window shows the recommended dump (name, 7.30 GB, ISO SHA-1).
    - **Steps** (one bar): Checking the disc, Installing the game (copy the program, `portable.txt`;
      extract the disc into `game\`), Compiling shaders (the installed exe with `--build_shaders`
      and a progress file; the same run saves the title image from default.xex; then the recipe marker
      and `gpu.txt` = `setup::GpuFingerprint()`), Creating shortcuts (`topspin3.ico`, 16-256 px from
      the 64x64 title image, Start menu and desktop). `setup.txt` marks it done.
    - **Later starts:** straight into the game. Redone before play, in a small one-bar window, only
      when the port's shader recipe changed (`topspin3_prepared.txt`) or the graphics card or driver
      changed (`gpu.txt`). Switches: `ts3_setup`, `ts3_setup_force`, `ts3_gpu_check`.
    - **Display:** the SDK defaults already give the first start borderless fullscreen on the desktop's
      mode (`fullscreen = true`, `fullscreen_mode = borderless`); the game stays the console's 60 Hz
      (`video_mode_refresh_rate = 60`; above 60 runs fast, NOTES 23).
    - **Proof** (`tools/setup_proof.ps1`, 19:25-19:29, run lock held; GRAW's game running at the same
      time; shortcuts into `work/inst1_shortcuts`, never the real desktop or Start menu):

      | check | result |
      |---|---|
      | Knights Contract ISO picked | refused: "This isn't Top Spin 3 (title 4E4D0821)"; Install greyed, nothing copied (`setup_refuse`) |
      | Top Spin 3 default.xex with its version field changed to 2 | refused: "This Top Spin 3 disc (version 00000002) isn't supported yet" (`setup_refuse_v2`) |
      | Install from the ISO into work/inst1 | 8 s; 96 game files, 3.97 GB; 736 shaders + 794 pipeline descriptions from the game files in 23 ms, 793 pipelines built in 519 ms (NVIDIA's own cache warm) |
      | Shortcuts | Desktop and Start menu "Top Spin 3.lnk" -> inst1\topspin3.exe, icon topspin3.ico, folder inst1 |
      | Later start (no arguments) | no window first; title "Top Spin 3"; window 0,0 2560x1440 without a caption on a 2560x1440 screen |
      | gpu.txt driver faked (98960000 -> 00000001) | "Updating shaders for your new graphics driver" window, shaders redone in 1.5 s, gpu.txt back to the real line, then the game |
      | That run: `match_quick` to a live match (97.5 s) | 793 pipelines loaded at start in 57 ms; 0 pipeline builds in play; one `[first use]` line on the boot frame (the HLSL font shader, queued 5 ms before, waited 5.7 ms, before anything is on screen; as `ph_m2`, NOTES 17). Frames over 36 ms: 8 (boot 83 ms at 7 s; 5 at the match load, 72-76 s, the game loading, "no commands", as `warm2` in NOTES 16; 2 GPU waits, 38 and 58 ms at 76 and 81 s, with GRAW's game sharing the GPU) |
      | Done page's Play (`setup_test_play`, work/inst2) | the installed copy started, title "Top Spin 3" (stopped by its pid) |

    - Not checked: the setup window by hand (only its own test mode), a cold NVIDIA driver cache
      (the compile took 0.5 s because the driver had these pipelines), the window icon on the
      installed copy (set from `userdata\topspin3_icon.png` as before, not looked at).

25. **Installer details and keyboard / mouse (owner's additions ~19:30, round 3; builds `setup_src`,
    `kb1` = SDK d1bf389d).**
    - **SDK d18569e9 (native setup, for every game):** `Options::disc_icon` / `Options::icon` put the
      game's icon on the setup window (title bar, taskbar, and left of the name in the window); a slot
      takes an extracted folder (Browse accepts its default.xex; `DiscImageBytes` / `ExtractDiscImage`
      copy a folder); `DiscCheck::note` shows an accepted disc with a caution line. Settings overlay:
      `frame_rate_recommended` (default 60) labels that rate "60 FPS (Recommended)".
    - **Game side:** the icon comes from the picked disc's own default.xex, read without running the
      game (`TitleImageFromXex`: retail-key AES, the XEX's LZX blocks, then the same XDBF title-image
      search as before). Disc check wording: the tested dump "Ready ... version 0.0.0.1, the version this
      port was made from"; another dump or a folder with that same game program is accepted with a
      "not tested" caution; another version: "This isn't Top Spin 3 version 0.0.0.1 (USA, Europe), the
      version this port was made from (this one is x.x.x.x). It can't be installed."; another game: "This
      isn't Top Spin 3 ... It can't be installed." The install writes `draw_resolution_scale_x/y` into
      the new `topspin3.user.toml` from the primary display's height: ceil(h / 720 - 0.15), 1..4
      (800 -> 1x, 1080 -> 2x, 1440 -> 2x, 1600 -> 3x, 2160 -> 3x, 2880 -> 4x). Play on the Done page starts
      the installed game (entry 24).
    - **Measured** (20:08-20:12, run lock held; GRAW ran its own tests at the same time without the lock,
      its logs `mrg1` / `mrg120u` written 20:11 / 20:12): ISO install into work/inst3 in 20 s, window
      with the game's icon and "Ready" (`inst3/setup/00_choose`); user.toml `draw_resolution_scale_x = 2`
      on this 2560x1440 display; later start, title, borderless 2560x1440, shortcuts, faked driver ->
      update window -> match as in entry 24. The scripted play run had 180 frames over 36 ms, all "no
      commands" (the game's own thread late) from the menus on, against 8 in entry 24's run: GRAW's runs
      at the same time are the likely cause. Checked 20:37-20:41 on a quiet PC (run lock, no other game
      running), build `kb1`, `match_quick`: `mnk_mode` on 11 frames over 36 ms, off 10, so not the keyboard. Folder install (the project's extracted game/ -> work/inst4): caution line shown
      (`inst4/00_choose`), 96 files copied, 5 s.
    - **Keyboard and mouse** (config/topspin3.runtime.toml, switch `mnk_mode`, on): the SDK's keyboard pad
      into player 1 next to any controller. Layout from Top Spin 2 PC (S safe/flat, D topspin, A slice, W
      lob, Q modifier; arrows to move) on Top Spin 3's own buttons (its tutorial text: flat / lift /
      slice, lob, accuracy and power risk-shot triggers, left stick move and aim, right stick stick
      shots): S = A (flat), D = B (topspin), A = X (slice), W = Y (lob), Q = LT (accuracy), E = RT (power),
      arrows = left stick, I/J/K/L or numpad 8/4/2/6 = right stick, Z / C = LB / RB, Escape = START, Tab =
      BACK; menus also Return / Space / left click = A, Backspace / right click = B, mouse wheel = d-pad
      up / down. SDK d1bf389d: wheel notches and side buttons as keys, and an input-script `key` command
      for tests. Test `kb1` (`tests/input/keyboard_match.txt`, keys only): Escape passed the title,
      Return went through every menu into the live match, Escape opened the PAUSE MENU (`105_resumed`).
      The arrow / D presses fell during the point's end cut-scene: movement and swing not shown yet.
    - **Not done yet:** (mouse pointer and Escape as back: entry 26; keyboard prompts: entry 27); keyboard prompts in the
      game's prompt style (its button glyphs are characters in its own font: U+2123-2125 the three shot
      buttons, U+2126 lob, U+212E / U+212F the triggers, U+214B / U+214C the sticks).

26. **Mouse in the game's own menus (2026-12-18 evening, switch `ts3_menu_mouse`, on; builds `txt1`-`txt5`,
    `mouse1`-`mouse4`, SDK 488dcde0).**
    - **Where things are on screen:** every text goes through `sub_822F6D60` (r3 the text node, r4 its draw
      context). The context holds a 4x4 matrix (+0x00 scale, +0x30 / +0x34 translation) already composed
      with the row it sits in (+0x54 = the parent context: a row's own scale 0.9, 1.0 when focused); the
      node holds its text pointer (+0x34, UTF-16BE) and box (+0x3C..+0x48), its parent node at +0x10. In
      the game's 2D frame (480 units tall, origin at the screen centre, y up; 1.5 px per unit at 720p) the
      rows land on their bars within 3 px (run `txt3`: main menu, SELECT MODE popup, OPTIONS; research
      log `ts3_text_log`).
    - **Which row has the focus:** the game draws its A glyph (U+2123) left of the focused row, or its
      left / right arrows (U+214D) on a focused value row. Each row has its own glyph node, and the dimmed
      menu behind a popup keeps drawing its glyph (in `mouse3` it came after the popup's in draw order),
      so the live one is the glyph node that appeared last. The list = the texts that join the focused
      text at the nearest common ancestor (popup rows, not the menu behind), grouped into lines.
    - **What the mouse does** (`src/topspin3_mouse.cpp`, a 125 Hz thread on the last whole frame of
      texts): pointer moved onto another row -> d-pad presses one at a time, each after the game shows the
      focus moved, until it's there (the game animates and sounds as with a pad); a still pointer leaves
      keys and pads alone; left click on a row -> the same, then A once the focus has sat 3 frames (on a
      value row: right, the next value); right click B and the wheel up / down are bindings; Escape is B
      while a list is shown, START otherwise. Left click and Escape are taken from the bindings only while
      a list is shown and while held, so the game never sees half a click.
    - **Measured** (`tests/input/mouse_menus.txt`, pointer and keys by script, build `mouse4`): main menu
      hover EXHIBITION -> CAREER (1 step), -> OPTIONS (6 steps), -> EXHIBITION (7 steps); click on
      EXHIBITION opens SELECT MODE; hover DOUBLES / SINGLES moves the popup's focus (`051_hover_doubles`);
      Escape closes it (`054`); hover OPTIONS + click opens OPTIONS; hover SPEED UNITS + click: MPH -> KMH
      (`065_click_value`); Escape back to the main menu (`068`).
    - **Tried and wrong:** `mouse1`: following the pointer only while it moved (stopped after 4 of 6 rows);
      the focus glyph blinks out for a frame while it moves, so "no menu" released the click to the game
      as A on the wrong row (PLAYER CREATOR); the last-drawn glyph picked the menu behind the popup.
    - **Not checked yet:** the in-match pause menu, the player and court pickers (left / right lists),
      message boxes; the pointer's visibility (the SDK window shows the system pointer; hiding it in play
      is the shared input layer's job, ORDER.md round 3).

27. **Keyboard prompts in the game's own prompts (2026-12-18 late evening, switch `ts3_key_prompts`: auto
    (default) / keyboard / pad; builds `kp1`-`kp7`, `fin1`-`fin3`, SDK 2044d462).**
    - The game's button pictures are characters of its own font inside its strings: U+2123 A, U+2124 B,
      U+2125 X, U+2126 Y, U+212B START, U+212C BACK, U+212E / U+212F the triggers, U+214C left stick,
      U+214B right stick, U+214D d-pad left / right (`Core.arc` text tables, all five languages). While the
      keyboard / mouse is the device last used (SDK `KeyboardLastUsed`, from the active-device tracker),
      the text draw (`sub_822F6D60`) is given a copy of the string with those characters as the bound keys'
      names in the game's own font and colours, `[S]` style (brackets: `ts3_key_prompt_open` /
      `_close`). No art is added or shipped.
    - The game's strings are counted: 16 bytes before the characters hold an allocator pointer, the length,
      the capacity and a reference count (run `txt6`). A bare copy drew nothing (`kp1`, `kp2`: the A mark,
      "CANCEL", "BACK" all vanished); with the same header (count pinned high) it draws (`kp3`).
    - Which key is named: prompts in capitals are menu prompts and name keys that work on every screen:
      A = Enter, B = Backspace, START = P (the preferred key if bound, else the binding's first). Sentences
      (tutorials, they have lower case) name the play keys (A = S, B = D, X = A, Y = W, triggers Q / E,
      sticks ARROWS / IJKL). A lone glyph (the focus mark beside a row) keeps the game's picture: as text it
      sat white on the white bar (`kp3`). Tried and wrong: naming Escape for B where it is back (`kp6`): the
      label then depends on whether the mouse code sees a row menu, and the OPTIONS footer showed the other
      key for a moment (`fin1`).
    - Measured (`tests/input/keyboard_match.txt`, keys only, build `fin3` / `kp7`): SELECT MODE "CANCEL
      [BACKSPACE]"; player select "[ENTER] CONTINUE [W] RANDOM [A] INFO [P] LOAD PLAYER [BACKSPACE] BACK";
      venue "[ENTER] CONTINUE [W] RANDOM [BACKSPACE] BACK"; pause menu "[P] RESUME [BACKSPACE] BACK";
      OPTIONS "[BACKSPACE] BACK". Pad-only run (`fin1_pad`, scripted pad): the console's pictures, 9 frames
      over 36 ms.
    - **Escape:** back (B) in row menus, START elsewhere and on screens that prompt START (the pause menu's
      RESUME), so it opens and closes the pause menu; P is a second START key (config). Measured `fin3`:
      Escape in the match paused, P resumed, P paused again; Escape back in SELECT MODE and OPTIONS
      (`fin3_mouse`). Not understood: a P press 2 s after the serve (t = 100.5 s) did nothing in three runs
      (`kp7`, `fin2`, `fin3`) while Escape at the same moment paused in `kb1`. Not checked: Escape closing the
      pause menu (the sequence shifted), switching back to pad pictures when a real controller is used
      (scripts have no device).
    - **Tutorials (2026-12-19 14:25, Top Spin School, no career save needed; build `pick1`, run `school1`,
      `tests/input/school_keys.txt`, keys only):** the intro pages read "[A] SKIP ... [ENTER] NEXT"; the
      lesson box "How to swing" reads "Press [S], [D] or [A] to prepare the swing. Point [ARROWS] in the
      direction you want to aim. Release [S], [D] or [A] to initiate the swing", footer "CONTINUE [ENTER]
      BACK [BACKSPACE]"; the school menus "Back [D]" (B as a sentence: D is B's play key, and works there).
      Left as the console's pictures: the pictures inside two intro pages (an A button, LT + A: art in the
      page's image) and the lesson HUD's effect box (an A button). The HUD box is art too: at that moment
      the HUD's four text nodes hold "1/6" and three empty strings (`stext1`, `ts3_text_log` from the
      script, `tests/input/school_textlog.txt`). Changing them would need new pictures: not done.
    - **Career (2026-12-19 17:36, build `panel4`, run `ckeys1`, `tests/input/career_keys.txt`, keys only, from
      the test save `work/saves/created_player` copied into the run's own user data):** PLAY CAREER "[ENTER]
      PLAY [BACKSPACE] CANCEL DELETE [A]"; the WARNING box "[ENTER] OK [BACKSPACE] CANCEL"; GENERAL BRIEF,
      OBJECTIVES / COACH TIP and the opponents "[ENTER] NEXT"; the AMATEUR hub "[P] OPTIONS ... [W] PLAYER
      AREA"; the venue card "CONTINUE [ENTER]"; in play "[W] TO REPLAY". Only the lone A on the chosen
      opponent's card stays the pad picture (the focus-mark rule above).

28. **PC SETTINGS drawn by the game (2026-12-19, coordinator's order "native, like Forza 3 and Knights
    Contract"; builds `pcs1`-`pcs17`, proof run `pcs17a`, `tests/input/pc_settings.txt`; SDK unchanged).**
    PC SETTINGS in the main menu no longer opens the SDK overlay (kept only behind `ts3_pc_settings_overlay`,
    Debug, off). The pages are the game's own row sets in `SMainMenu`, driven by port Lua (`kPcSettingsLua`
    in `src/topspin3_menu.cpp`) with `rex::ui::SettingsModel` behind them (`src/topspin3_pc_settings.cpp`,
    no ImGui):
    - **Categories** (DISPLAY, GRAPHICS, PERFORMANCE, AUDIO, CONTROLLER, KEYBOARD AND MOUSE): the main
      menu's rows relabelled ('{0}' text), the others hidden (a hidden row takes no room, `optr1`), bar
      name "PC SETTINGS". They end at OPTIONS' row (Button8): back from OPTIONS the game focuses that row.
    - **A page**: the OPTIONS row set opened by OPTIONS' own action (`$SMainMenu.A6234`: the slide,
      panel, arrows, B BACK are the game's). Slots ButtonOption2, 4, 5, 6 (label `ValueLeft`, list
      `ValueList`); up to four rows show, more scroll (GRAPHICS has five). The bar names the page and
      adds "(APPLIES AT THE NEXT START)" on rows that need a restart.
    - **Values**: a list's items are placeholders (MappingName of a stock string no OPTIONS list uses:
      `CamTV` / `CamZoom`); the host draws the setting's choice over the value text (`ts3:pcv <node>
      <text>`, swapped into node+0x34 at the draw). Left / right is the game's own list change; its
      SelChange (SPEED UNITS' action, wrapped: `__Action_54`) reports the new index and the port applies it
      at once (`SettingsModel::Choose` + `SaveAll`, or the cvar + `topspin3.user.toml`), then reads all
      rows back (a choice can change others).
    - **Live**: `screen_mode` BORDERLESS -> EXCLUSIVE -> BORDERLESS in `pcs2a` and `pcs17a` (log "PC
      SETTINGS: screen_mode = choice 2 / 1"); `sharpening` 4 -> 5 -> 4 (`pcs17a`, 060 shows 5). Rows that
      wait for a restart say so. Since NOTES 29 a change is held until Apply (X), and no row waits for a
      restart.
    - **Back**: B on a page runs the row's stock back action (slide), then 0.9 s later puts the focus on
      the category and the name back (`TS3PcLater`, run by the host from the text draw; the game focuses
      and names last). Presses during that slide: Up / Down move the category, A opens it (`pcs17a`: B, DOWN
      200 ms later, A 700 ms later reached PERFORMANCE). B on the categories restores the main menu.
    - Real OPTIONS after the PC pages: its rows and values as before (MPH, TV, YES, NORMAL; `pcs17a`
      088 / 089). No access violations in any `pcs` run.
    - `ts3_pc_menu_rows` is now **on** by default.
    - **Open bug (not from the pages):** with the PC rows on, the real OPTIONS page shows ACHIEVEMENTS and
      CREDITS as empty space. Their texts are drawn at the right places (`of10d`, `ts3_text_log`), but they
      can't be seen. It happens before any PC page (`of10b`), and the rows-off build shows them (`optp3`).
      Not the spacing change (`of13a`), not the template names (`of12a`). New nodes numbered after the
      stock ones (no renumbering) hang the game at the main menu (`of11a`). They are the last two TButton
      instances in the graph; the cause is open. Switch: `ts3_pc_menu_rows=false` brings them back.
    - Pause menu: unchanged (`ts3_pc_pause_rows`, off; the rows still aren't drawn, NOTES 22). PC SETTINGS
      there prints `ts3:settings` (overlay only with the test switch).
    - Not checked: mouse on the PC pages; a KEYBOARD AND MOUSE change in a match; controller rows on a
      real DualSense.

29. **PC SETTINGS: pending changes, Apply, Restore defaults, no restarts (2026-12-19, coordinator's
    order "settings part B"; builds `pa1`-`pa6`, proof run `pa6b`, `tests/input/pc_apply.txt`; SDK: the
    three `settings-model` commits, cherry-picked clean).**
    - **Held until Apply**: opening a page holds the changes (`SettingsModel::HoldChanges(true)`; the
      KEYBOARD AND MOUSE cvars are held by the port, `topspin3_pc_settings.cpp`). A change shows on the
      page and nothing else happens (log "resolution = choice 1 (held)").
    - **X: Apply** (keyboard: X's key, A by default). With changes, the game's message box asks "APPLY THESE
      SETTINGS?"; YES runs `ApplyChanges()` (applied now, saved). Without changes nothing opens (log
      "nothing to apply"). The bottom bar shows `{X} APPLY {Y} DEFAULTS {B} BACK` in the game's button
      pictures, or the keys' names while the keyboard is in use (`[A] APPLY [W] DEFAULTS [BACKSPACE] BACK`,
      as the game's own prompts; `pa6k`).
    - **B with changes**: the same question; YES applies, NO puts the old settings back (`RevertChanges()`),
      then the page closes as before (`pa6b`: 2560 x 1440 kept after 1280 x 720 then B, NO).
    - **Y: Restore defaults**, its own question ("RESTORE THE DEFAULT PC SETTINGS?"); YES =
      `RestoreDefaults()` + `ApplyChanges()`, and the KEYBOARD AND MOUSE rows go to the shipped
      `topspin3.toml`'s values (`mnk_mode` on, not the code default off: `pa2`).
    - **The box** is EXIT GAME's (database -788260004, `PushLayer("SMessageBox")`) with type 923135837 (YES /
      NO, NO focused first, as the game's own questions). The host draws the question over the stock text
      (the box's `|Message` node, named by its `__Action_26`, wrapped). Answers in field -1967890647: YES
      1303016265, NO -231863107, B 1371193412 (`pa2`, `pa3`). The box opens 250 ms after the press.
    - **No restarts**: in game every row now applies at once (log "PC SETTINGS: rows that apply at the
      next start: none", every `pa` run). The internal resolution is the render scale at the game's 720p
      (`reset_gpu_context` = `RequestContextReset`): "render scale 2 applied now", then "GPU context
      rebuilt in 2043 ms" (`pa6a`; 1737-2048 ms in `pa3`, `pa4`). The picture holds the last frame for
      those ~2 s. Still needing a restart: nothing in these pages. The game's own 1080p mode is not offered
      (NOTES 21), and the picture shape (`aspect_ratio`) has no row here (the game has no wide setup).
    - Real OPTIONS afterwards: MPH, TV, YES, NORMAL, its stock bar; X and Y do nothing there (`pa6b` 094,
      096). No access violations in `pa3`-`pa6b`; RTX 4090 in every log.
    - Fixed on the way: EXIT GAME's question took a box's "closed" report with Value false (a box opening
      clears the flag) as an answer; only `true` counts now (both questions).
30. **Performance overlay, the game's side: HUD map, theme, font (2026-12-19, coordinator's order; RECOMP_BRIEF
    "Owner's additions (2026-12-19)").** The SDK draws the overlay (perf-overlay a9128003, taken as `36ef8bf0`);
    the game gives the areas its HUD uses, a corner, a theme and its font (`src/topspin3_overlay.cpp`).
    - **Wired and seen** (RTX 4090, build `wide2` = the HUD table below, the scoreboard theme, Enigmatic_22):
      The SDK's settings model puts "Performance overlay" (Off / Basic / Advanced) on its Display page, so
      PC SETTINGS > DISPLAY lists it (from the code; that page not looked at in a run yet). `ar169`
      (16:9, Advanced, title screen): top-left, grey box, red labels, near-black outline, red graph; the HUD
      areas (`perf_overlay_show_hud_areas`) where the table says. `ar1610` (Basic) in play: top-left, clear of
      the far marker and the scoreboard. `wide2` (21:9, Advanced): top-left of the wide picture, in the game's
      font ("ts3 overlay: font Enigmatic_22 from Core.arc, 96 glyphs, line 39 px").
    - The font is read once (the SDK asks again while it gets none). First try `ar169`: "no Enigmatic_22
      sheet": the texture's size is the fetch constant's dword 2 (header word 9), not word 10.
    - SDK bug seen (SDK-FIXES): while guest frames stall the overlay shows thousands of FPS (`wide1`: 7013 at
      17 s, 7855 at 90 s).
    - **HUD areas, measured** in the game's 1280 x 720 picture, as fractions of it (x0-x1, y0-y1). Frames:
      `fullmatch1` m000-m024 (Roland Garros, full match), `tour_career`, `tour_school`, `pause1`.
      Picture `work/hud_grid.png` and `work/hud_grid2.png` (lines every 0.05).

      | screen | element | x | y |
      |---|---|---|---|
      | play | scoreboard (1 set column; +0.017 per set played, 5 sets about 0.25, computed) | 0.071-0.188 | 0.853-0.917 |
      | play | far player's marker (CPU / P2), follows the player across the far baseline | 0.15-0.85 | 0.03-0.12 |
      | play | near player's marker (P1), follows the player | 0.05-0.95 | 0.35-0.90 |
      | play | "Y TO REPLAY" + camera icon (after each point) | 0.762-0.932 | 0.089-0.146 |
      | play | centre popups (Match Point, SECOND SERVE, 40-0, Break Point) | 0.325-0.675 | 0.478-0.527 |
      | between points | player card | 0.62-0.94 | 0.655-0.878 |
      | match intro | weather panel | 0.39-0.94 | 0.74-0.88 |
      | match intro | venue / players card, CONTINUE | 0.19-0.81 | 0.23-0.82 |
      | set end | set statistics, CONTINUE | 0.20-0.79 | 0.15-0.89 |
      | replay | letterbox bars (black, free) and the camera icon | full width; icon 0.90-0.93 | 0-0.079, 0.921-1; icon 0.09-0.145 |
      | pause | pause menu and its bar | 0.29-0.69 | 0.40-0.71 |
      | menus | main menu: logo, rows, red bottom bar | 0.22-0.77; bar full width | 0.36-0.84; bar 0.89-0.96 |
      | menus | career / school pages: header band and panels | 0.13-0.94 | 0.07-0.96 |
      | menus | Top Spin School logo (top-left) | 0.13-0.31 | 0.09-0.33 |
      | menus | button prompts: SKIP / OPTIONS bottom-left, NEXT / Back / CONTINUE bottom-right | 0.07-0.12; 0.87-0.93 | 0.89-0.92 |
      | dialogs | message boxes (WARNING, EXIT GAME, PC questions) | 0.34-0.68 | 0.36-0.66 |

    - **Default corner: top-left**, inside x 0-0.12, y 0-0.08 of the picture: nothing of the HUD was seen
      there in any frame (play, replays, intros, set stats, pause, every menu page, dialogs). The next free
      place is the left edge below it (x 0-0.12 down to y 0.33) except on Top Spin School's list (logo from
      x 0.13, y 0.09: still clear). Top-right is not free (replay prompt, career player card at 0.80-0.87,
      0.07-0.20); the bottom corners hold the scoreboard and the button prompts.
    - **Theme, from the HUD's own panels** (colours read from `fullmatch1` m004 / m012 at 1280 x 720; crops
      `work/hud_theme.png`). Two styles in the game:
      - Scoreboard (play): light warm-grey cells RGB 189,180,177 with black text (cap height 14 px = 0.019 of
        the picture height, row 21 px = 0.029), the score cell red 157,21,6 with white digits, a 2 px
        near-black outline 5,4,4 with rounded corners, 1 px dark lines between cells. No transparency.
      - Panels (weather, player card, stats, pause): a header strip from black 26,28,26 to red 173,30,8 on
        the right, with white capitals; rows of light grey-white (about 235-247) with black text; a thin
        light border, rounded corners.
      - **Proposed overlay theme: the scoreboard's.** Basic: one cell "FPS" on red 157,21,6 in white, the
        number in a 189,180,177 cell in black, 2 px 5,4,4 outline, rounded corners, row height 0.029 of the
        picture height (21 px at 720p, 42 px at 1440p). Advanced: the panel style, header strip "PERFORMANCE"
        (black to red, white capitals), one light row per value (label left, value right, black), the
        frame-time graph in red 157,21,6 on the row colour.
    - **Font: the game's own, in `Core.arc` of the player's game folder** (never shipped). Three fonts, each a
      512 x 512 glyph sheet and a glyph table:
      - Sheets: block at file offset 18197910, an `XPR2` resource with 7 `TX2D` textures, three of them
        `Enigmatic_22` (body text), `KimberlyBlack_28` and `KimberlyWhite_28` (headers, the bold capitals of
        "CURRENT WEATHER"). Each is DXT5, 512 x 512, Xenos-tiled, 16-bit-swapped, data at +0x4000, +0x68000,
        +0xC8000 from the data start (2048 + 12 bytes into the block). Decoded offline to
        `work/font_*.png` / `work/fonts_sheet.png`: the glyphs and the Xbox / PlayStation button pictures.
      - Glyph tables: blocks at 18651546 (Enigmatic_22, 308 glyphs) and 18654277 / 18656833 (Kimberly
        Black / White, 266 glyphs, same metrics), copied again at 18663744 / 18666475 / 18669031.
        Little-endian: u32 version 6, line height 39, sheet 512 x 512, 29, 54 ranges; 54 Unicode ranges
        (u16 first, last); u32 glyph count; per glyph 28 bytes: float u0, v0, u1, v1 (fractions of 512),
        int16 x offset, width, advance, 3 more. The first glyphs check out against the sheet (space: advance 9,
        no width; "!" at u 30-35 of 512, 4 px wide, advance 6).
      - The string tables also name `Accidental Presidency_32` and `LCD_30`, but no sheet of either is in
        Core.arc, Global.arc or GameplayEOP.arc: not loaded by this game.
      - **Loading at run time:** open `game/Core.arc` read-only (the port's own `tools/arc.py` /
        `ts3::PrepareShaders` reader: `PAM-ZLB` blocks, 64 KB zlib chunks by stb), take the two blocks by
        offset (checked by their first bytes: `XPR2` + the names; the table's 6 / 39 / 512 / 512), untile
        and decode DXT5 into RGBA, and build the overlay's atlas from the glyph table, with no fonts written
        to disk. If anything doesn't match, use the plain font. The overlay's text is capitals and digits:
        Enigmatic_22 for values, KimberlyWhite_28 for the header.
    - **OPTIONS > ACHIEVEMENTS: hidden** once the SDK drops the achievements view (the row would otherwise
      do nothing). Until the `perf-overlay` branch is taken, it still opens the view. Whether hiding it also
      fixes the empty ACHIEVEMENTS / CREDITS rows (NOTES 28, open) is to be tried then.

    - SDK fixes taken 2026-12-19 12:52 (perf-overlay 870a7a2a degree sign, da0c6063 FPS bounded by the
      last second's frames, switch `guest_frame_rate_bounded` on; `topspin3` 677c6bd2, main 25ee0b1). Run
      `ovl219` (build `ovl1`, match_quick, 1680x720 21:9 windowed, Advanced, a present every 3 s, 32
      pictures): 1 FPS / 1000 ms at 4 s (the boot stall), then 56-60 FPS, 30 FPS in the court fly-overs
      (the game's own rate there); no reading in the thousands. The temperature reads "38°C" with the ring.

31. **Wide pictures: 16:10, 21:9, 32:9 (2026-12-19, night list item 9; `src/topspin3_widescreen.cpp`).**
    The switch is `aspect_ratio`: 16:9 is the console; the others are auto, 16:10, 21:9 and 32:9. It is in
    PC SETTINGS > DISPLAY > Picture shape and applies at once. This is Forza 3's method (SDK cherry-picks,
    SDK-FIXES), set up per game.
    - **3D, Hor+.** The game's only 16:9 float, 0x820DF8AC, gets the picture's aspect. Its readers:
      `sub_82225240` (when the widescreen flag at `*(0x82C64BE8)+104` is set), `sub_821EAAE0` and
      `sub_821F6210`. The render target is made wider (`draw_resolution_scale_x_factor` = aspect / (16/9)).
      `wide1` (21:9): the court is the same height as at 16:9, with more crowd at both sides.
    - **The 2D layer** is drawn as a flat 3D scene:
      - World matrix in c177-c180, a 16:9 perspective view-projection in c181-c184, vertices (x, 0, z).
      - So the SDK's per-draw squeeze reads the draw's extent through those matrices: new mode `w`, SDK
        `a8c33837`.
      - It applies to the game's four 2D vertex shaders, and to depth-off draws only
        (`ui_squeeze_depth_off_only`; the 3D court's draws have depth on).
      - `wide1`, before this: the 2D layer stretched 1.30x.
      - `wide2`, after: the scoreboard is 122 px wide vs 126 at 16:9 (same height), the markers keep their
        shape, and the backgrounds and red bars fill the width.
    - **HUD at the edges, menus in the middle.**
      - `ui_wide_hud` moves edge draws to the picture's edges. It also cut the menus' page headers
        ("ASSIGN POSITIONS", "VENUE SELECTION", `wide2`).
      - It's now on only while nothing but the match's own scenes are shown: SIGMatch, SIGPlayerID,
        SInGameReplay and SField*.
      - The shown scenes are tracked from activation (`sub_822DEF58`) and deactivation (`sub_822DF018`,
        found from its "$%s.OnDeactivate" string at 0x820D391C).
      - Switches: `ts3_wide_hud` turns this on; `ts3_wide_log_scenes` logs the set.
      - `wide3` (21:9, build `ach2`): every menu scene keeps the HUD off, and the headers are whole and
        centred (`present_044124`, `present_064174`). In play the scoreboard is at the left edge
        (`present_088258`).
      - `wpause`: the pause menu opens with SInGame, so the HUD goes back to the middle, and it returns to
        the edges when SInGame goes. Known: the scoreboard steps toward the middle while paused.
    - **16:10.**
      - The SDK took the window's 1280x800 as the guest video mode, so the 16:9 game stretched (`ar1610`).
      - New SDK switch `video_mode_follows_window` (true = as before, `215a7f06`). The port sets it false
        (port switch `ts3_video_mode_from_window`, off), so the mode stays at the preset.
      - `ar1610c`: frontbuffer 1280x720 in a 1280x800 window, bars above and below, the court's shape right.
      - At 16:10 the picture is the 16:9 picture with bars. Nothing more can be shown: the game draws 16:9.
    - **32:9** (`wide329`, 2560x720): the court is centred, the crowd reaches both edges, and the
      scoreboard is at the left edge.
    - Not checked:
      - movies at 21:9 / 32:9 (they go through the picture draws `:f`; these scripts skip the boot movies);
      - menus at 32:9;
      - a real ultra-wide monitor.

32. **Frame rate above 60: 120 frames a second at the game's own speed, by replaying each frame
    (2026-12-19, night list item 7; SDK `frame_interpolation`, TS3 PC SETTINGS > PERFORMANCE > Frame rate,
    off by default).**
    - **Why not a higher rate.** The game steps a fixed amount per frame (NOTES 12, 18, 23): 1.5x at 90 Hz,
      ~1.7x at 120. The players' 1/60 constant changed nothing (`rt1`). The once-a-frame function
      (`sub_82203288`) is a chain of more than 60 virtual update / draw calls, with no draw step to call
      again on its own. So the game keeps running at 60, and the extra frames come from the GPU side.
    - **How (SDK, `src/graphics/command_processor.cpp`):**
      - While on, the CP records each frame: every packet as it was in memory (indirect buffers inlined),
        the register file at the frame's start, and every float-constant write (registers 0x4000-0x47FF),
        with the writes before each draw counted.
      - Each draw gets a key: its vertex / pixel shaders, index buffer address, index count and primitive
        type. The k-th draw of a key in this frame matches the k-th in the frame before.
      - At the frame's swap the CP replays the frame twice from its start registers:
        - first with the matched draws' constants halfway between the two frames, then presents;
        - then exactly, and presents again, half a guest frame (8.3 ms) after the guest's swap arrived.
      - A draw whose constants jump (more than half their size: a cut, a new object) or are written in
        another layout is drawn as in the frame itself. With more than 60 % of matched draws jumping (a
        camera cut), or under 80 % matched, the frame is shown once.
      - In a replay, fences, interrupts, waits, memory writes and the scratch writeback are skipped.
      - The skid marks' vertices (the XPS window, NOTES 20) are rewritten between draws, so a replay at
        the swap read only the last ones and drew dark wedges by the net (`interp1`, and `interpx` with
        no blending). The recording now keeps the bytes each such upload read, and a replay uploads
        those. No wedges in `interp2` / `interpx2` (`094_m02`).
      - Presenter: told 2 outputs per frame. Frame pacing counts 120 then, and a guest output waits (up
        to 20 ms) until the one before has been taken, so the in-between frame is never replaced unseen.
        Before that, with a UI drawer on (the FPS counter), the two refreshes 4-6 ms apart could merge
        into one paint.
    - **Measured (build `interp2`, Roland Garros, `tests/input/interp_quick.txt`, 1280x720 window on the
      144 Hz monitor, the FPS counter on for the capture):**
      - Replay cost in play: 1195-1205 draws, 100 % matched, 28-94 drawn unblended. The blended replay
        plus its present takes 2.6-5.1 ms, the exact one 1.7-4.0 ms (`[interp]` log lines).
      - **The replay draws the same picture.** With `frame_interpolation_exact` (the in-between frame is
        the frame itself), consecutive presents alternate between a 0.00-0.01 mean grey-level
        difference (the same guest frame twice) and 0.30-0.52 (the next guest frame) (`interpx2`,
        `present_capture_burst`, `work/burst_motion.py`).
      - **Motion per present halved.** Blended, in play: consecutive presents differ by 0.27-0.30, two
        apart by 0.48-0.53 (`interp2`, second burst). In the 30 FPS close-up the in-between pictures
        alternate low / high (1.9 / 5.6, 3.2 / 6.2, 4.3 / 7.4). Nothing wrong seen in the 24 pictures.
      - **Stopwatch: the game's speed is unchanged** (`interp_timing`, build `interp2`,
        `set_timing.txt`, both run slots held so the PC was otherwise idle; `work/scorestrip3.py`,
        `work/snaps/interp_strip.png` against `speed60`):
        - At 20 s both runs show 0-0 in games and 0-15. At 240 s both show 3-1 in games at the same
          point. At 120 s `interp_timing` shows 2-0; `speed60` shows 2 games by 160 s (the scoreboard
          is only up between points). The 90 / 120 Hz runs of NOTES 23 were a set ahead by 140 s.
        - The game's own frame rate is as at 60: 60 in play, 30 in close-ups (`tools/fps_by_snap.py`).
        - Presents: 8.33 ms apart on average in 600-swap windows (120 a second) in menus and play, 16.7
          in 30 FPS close-ups. The spread is sd 0.6-0.8 ms in menus and ~3 ms in play: the in-between
          frame goes out once its replay is done (~4.5 ms after the guest's swap), the frame itself
          8.3 ms after the swap. With FIFO each takes its own refresh, so the display shows them a
          refresh apart (6.9 ms at 144 Hz, where 120 can't be even anyway). Not seen on a 120 Hz display.
    - **A whole route** with it on (`interp_explore`, build `pown2`, `explore_match.txt`, 28 snaps:
      main menu, setup screens, venue, close-ups, play, replays prompt): nothing wrong seen.
    - **Display gate.** Below 100 Hz (the compositor's rate) it stays off and logs it once: at 60 Hz
      every second present would wait for a refresh and slow the game. Not checked on a 60 Hz display.
    - **PC SETTINGS > PERFORMANCE > Frame rate: 60 (CONSOLE) / 120 (SMOOTHED)** (`frame_interpolation`,
      applies at once). It replaces the SDK's frame-rate row, whose rates above 60 only play fast here.
    - Not done: the ball and players are blended like everything else (their constants), not
      separately; replays in the swap add ~4-9 ms of GPU work per frame (fine on the RTX 4090; weaker
      GPUs untested); half a frame (8.3 ms) more delay than at 60.
    - **Overlay, HUD and menus with it on (2026-12-19 11:38, build `pown3`, runs `iov169` 2560x1440 16:9
      fullscreen and `iov219` 1680x720 21:9 windowed; `--show_fps_counter_detail=1`, a present captured
      every 6 s, 17 each):** the overlay (top left), menus (SELECT MODE, PLAYER SELECTION with its
      footer), the HUD (score box, P1 marker, CPU1 tag) and the replay banner draw as at 60, in place at
      both shapes; no doubled or torn HUD and no stray triangles in the 34 pictures. The counter reads
      120 FPS / 8.3 ms in menus at both; in play the captured moments read 60-120 (the capture itself is a
      2560x1440 write in that paint, so these are not timing; `interp_timing` is). In `iov169`, 29 of 30
      logged frames were 100% matched, 0 jumped.
    - **Open fault: a court fly-over at 21:9** (runs `iov219`, `iwipe2`, 1680x720 windowed). In one random
      intro shot (the FedEx side, the game at 30 FPS there), 18 of 88 consecutive presents (`iwipe2`,
      `present_b0043`-`b0073`) show a cyan band across the picture, a split where the lower part shows
      another place, long thin yellow lines from the top left, and a cyan quad by the net. They come in both
      kinds of present (in-between and exact). Not seen at 16:9 (`iov169`, 17 pictures, sparse) nor in
      `iwipe1` / `iwipe3` (other shots: the shot and the weather are random, so `iwipe3` with interpolation
      off is no comparison). Tried: a key drawn a different number of times kept unblended
      (`work/sdk_pairing_guard.diff`, build `esc3`): no change in `iwipe2`, taken back out.
    - **Same-shot baseline (2026-12-19 13:50, `tests/input/flyover_watch.txt`: the intro unskipped, a picture
      every 150 ms from 74 to 119 s, 21:9 windowed 1680x720, build `ovl1`):** with interpolation (`flyon1`)
      9 of 311 pictures have the band (76.0 s, 111.8-115.2 s); without (`flyoff1`) 0 of 311, and the same
      FedEx-side shot is in both (`flyoff1` 105-107 s). So it comes from the replay.
    - **Cause and fix (SDK `009f34db`, `frame_interpolation_frozen_draw_data`, default on):** a replayed
      frame asked for its vertex and index ranges again, and the shared memory uploaded what the CPU had
      written there since, i.e. the next frame half built: long thin triangles. During a replay the host
      copy is now drawn as the frame left it (pages the CPU rewrote stay invalid for the next real draw).
      Measured (build `frz1`): `flyon2` 0 of 316, with the same FedEx-side shot in 17 pictures (81.3-83.9 s);
      16:9 `flyon169` 0 (one detector hit is the venue screen's cyan seats).
    - **FPS counter at 120 (smoothed) fixed (SDK perf-overlay `40129b55`, picked as `c8760109`,
      `guest_frame_stats_presented`, default on; build `fps1`, 2026-12-19 16:38, one slot,
      `tests/input/cold_match.txt`, a 4K present picture every second):** in play (96-156 s) all 16 pictures
      looked at read 115-120 FPS / 8.3-8.7 ms (`fpsp1`); with the switch off, same build (`fpsp0`), 3 of 16
      read 59-60 FPS / 16.6-16.9 ms and the rest 110-119. The counters now count the frames that reach the
      screen.
    - Tests: `tests/input/interp_quick.txt` (match_quick with the log and two 12-present bursts). The
      burst capture (`present_capture_burst`, SDK) needs `present_capture_interval_ms` and a UI drawer.

33. **Offline shaders (SDK `offline-shaders`) merged and measured: kept off (2026-12-19, night list item 6).**
    Merge `5c87b250` (SDK-FIXES). Cold pair on the 4090, `match_quick`, empty SDK cache each, NVIDIA's cache
    off for the process (`__GL_SHADER_DISK_CACHE=0`; per the SDK session this doesn't fully stop the driver's
    Vulkan cache on 610.88), `--input_script_clock_from_first_poll`, build `wide1`:
    | run | switch | before the game | built during play | hitch lines (>50 / >100 ms) |
    |---|---|---|---|---|
    | `offc1` | `vulkan_offline_pipelines = true` | 1818 libraries for 658 shaders, 28.0 s | 39 libraries "made while playing", 36 over 16 ms, 12.0 s in all (up to 288 ms) | 120 (13 / 6) |
    | `stockc1` | false (the port's recipe, NOTES 17) | 793 pipelines from the recipe, 0.45 s | 1 pipeline waited 4.6 ms at its first draw | 91 (10 / 1) |
    The port's own recipe already gives a cold start with one 4.6 ms pipeline wait in play. The offline path adds
    28 s before the game and still builds pipeline libraries during play. The 39 are 35 fragment-shader
    (pixel) libraries, 3 fragment-output and 1 pre-rasterization (`offc1.log` "made while playing"; an
    earlier reading here counted the vertex shader named on each line, wrongly). Why (SDK session): 35 were
    pixel shaders drawn with mixed "centers and centroids" masks (7, 1FF, 7F, F, 3, 3F), and the offline path
    predicted only none and all.
    - **Second pair, SDK `offline-shaders` 75624758 (stored centroid masks, merged as `topspin3` adaa2391),
      build `offc2`, same conditions, both run slots held (2026-12-19 10:37):**
      | run | switch | before the game | built during play | hitch lines (>50 / >100 ms) |
      |---|---|---|---|---|
      | `offc2` | `vulkan_offline_pipelines = true` | 2171 libraries for 658 shaders, 9.3 s | 5 libraries, none over 16 ms (up to 4.2 ms: A8D1E41B, as the SDK session predicted, and trivial output parts) | 82 (9 / 1) |
      | `stockc2` | false (the recipe) | 793 pipelines, 0.45 s | 1 pipeline waited 4.5 ms at its first draw | 134 (9 / 2) |
    - So the fix works: in play the offline path is now as good as the recipe. It still adds 9 s before the
      game against 0.45 s, so it stays off for Top Spin 3. Why 2171 libraries took 9.3 s where 1818 took
      28.0 s in `offc1`: not known (the NVIDIA cache switch doesn't fully stop the driver's Vulkan cache, so
      the second cold run may not have been fully cold). The hitch lines over 50 ms are mostly the game's
      own waits (`wait_reg_mem`, "no commands") in loading, in all four runs. So the switch stays off for Top Spin 3; the merge stays in, so later SDK work can be taken.
    - If `vulkan_offline_pipelines` is ever turned on, turn on with it `vulkan_offline_ps_inputs_from_vs`,
      `vulkan_offline_param_gen_variants` and `vulkan_offline_vertex_fetch_baked` (SDK session, SDK-FIXES
      2026-12-19 ~18:10: on the 4090 at 3x, KC title / menu just under stock, GRAW multiplayer main pass -13
      to -14 %, ~1 s more preparation at boot). They do nothing while it is off. Not measured on Top Spin 3.

34. **OPTIONS: empty ACHIEVEMENTS / CREDITS fixed, ACHIEVEMENTS hidden (2026-12-19, night list item 2).**
    - **Cause of the empty rows (NOTES 28):**
      - The menus' texts are baked objects in a pack, keyed CRC("<template>_<n>_<node>"). n counts the copies
        of a template node name in the order they are made (`sub_82814E10` hands out the next key).
      - The main menu's pack was baked with 20 TButton copies. The two PC rows add two more after OPTIONS,
        so every later copy took a key two places on. The last two copies made, ACHIEVEMENTS and CREDITS,
        got keys past the pack's end, and so no text.
    - **Fix (`ts3_pc_rows_keys`, on):**
      - Every copy gets its stock key back.
      - The two new rows take the objects of Xbox LIVE's sub-rows ButtonOnline9 / 10. The PC build never
        shows those: the game stops at the sign-in question (NOTES 14).
      - ButtonOnline9 / 10 then take the spare keys 20 / 21.
    - `ach1` (build `wide1`, `options_rows.txt`, `--ts3_key_prompts=pad`):
      - The OPTIONS rows all have their texts.
      - CREDITS is reached with Down (`046_down6`) and opens with A (`050_after_a`).
      - The main menu rows keep theirs, and the PC SETTINGS / EXIT GAME labels are right (`055_back`).
    - **ACHIEVEMENTS hidden (`ts3_hide_achievements`, on).** With the SDK's 5848bb4e the row opens
      nothing, and the owner asked for it hidden.
      - At SMainMenu's activation the port hides `|ButtonOption7` and chains DEFAULT CPU LEVEL's Down and
        CREDITS' Up past it.
      - The PC pages' restore keeps it hidden.
      - `ach1`: Down from DEFAULT CPU LEVEL lands on CREDITS.
      - First try: the hidden row left a gap (`ach2`, `ach3`). Setting `translateY` on the control at
        activation did nothing. The layout node is `ButtonOption_8` (underscore, not the control's name),
        so the layout chunk now gives it `ButtonOption_7`'s PositioningInfo (y -131.3, from -153.3).
      - `ach5` (build `ach4`, `options_rows.txt`): CREDITS sits right under DEFAULT CPU LEVEL, with no
        gap (`045_down5`). (`ach4` itself never ran: its user data folder name was taken.)
    - **Mouse on the PC pages** (`pm4`, build `ach4`, `pc_mouse.txt`, `--ts3_menu_mouse_log=true`):
      - Pointing at DISPLAY (window 0.40, 0.594) and clicking opens the DISPLAY page (`048_display_page`).
      - GRAPHICS (0.40, 0.634) opens the GRAPHICS page (`055_graphics_page`).
      - A click on TEXTURE FILTERING steps its value from GAME DEFAULT to 2X. The log has
        `texture_filtering = choice 1 (held)`.
      - Escape asks "APPLY THESE SETTINGS?" (`063_question`). A on NO puts it back ("changes put back").
      - pm1 / pm2 hovered nothing on the categories page: the old test pointer (0.575) was on a row's edge.

35. **PLAN 6 checks: keyboard and mouse in the match (2026-12-19, coordinator's list).** Build `pown3`, keys and
    mouse only (`tests/input/plan6_checks.txt`, `--ts3_menu_mouse_log`), run `plan6a`:
    - **Pause menu by mouse: works.** Hover CAMERA moves the focus (`142_hover_camera`); a click steps it
      TV -> TV CLOSE (`144_click_camera`); a click on EXIT MATCH opens the game's warning box
      (`146` / `148_exit_box`).
    - **Player and venue pickers: the mouse did nothing.** A hover over another player (`051_hover_player`)
      or venue (`067_hover_venue`) leaves the focus. The pointer code follows the game's row menus (their
      focus glyph); the pickers are carousels without one. **Added (build `pick1`, run `picker1`,
      `tests/input/picker_mouse.txt`):** the pickers are told by their footers (RANDOM = Y prompt; INFO = X
      prompt only on the player picker). Player picker: a click on a player k places from the centre
      (125 units a place) steps the carousel k times, on the centre player A. Venue picker: a click on the
      strip's arrows steps left / right, on the venue picture A. Checked: right of centre -> Maria
      Sharapova (`053`), left -> Roger Federer (`055`), centre -> the outfit screen (`058`); venue right arrow
      -> US Open (`071`), left arrow -> Roland Garros (`073`), the picture -> GAME SETTINGS (`076`). Not done:
      a click on a venue icon (which icon has the focus isn't in the drawn texts).
    - **Message box by mouse:** the warning box ("[ENTER] OK [BACKSPACE] CANCEL") has no rows. A left click
      there is the A key (OK), a right click B (CANCEL), as bound.
    - **Escape on that box did nothing** (`152_box_escape`, `154`): Escape is B only while a row list is shown,
      START elsewhere. First fix (build `esc1`: no list, a B prompt and no START prompt anywhere in the
      frame) did nothing in `plan6b` (`119_box_escape`, `121`): the dimmed pause menu behind the box keeps
      its "START RESUME" footer. Second (build `esc3`): one text with a B prompt and no START prompt
      (the box's "A OK  B CANCEL" footer): seen (`plan6c`, "a B prompt without START"), still nothing, as
      the dimmed pause menu's focus mark still counts as a list with a START prompt. Third (build
      `esc4`): such a text makes Escape B even with a list shown (it appears only on the mode popup, the
      player picker's footer and this box, never in the pause menu or in play, `plan6c` log). **Works**
      (`plan6d`): Escape on the box goes back to the pause menu (`119_box_escape`), Escape again resumes
      (`121_escape_again`).
    - **A rally by keyboard:** arrows and D / S / A / W shots once a second for 16 s. The point lasted the
      whole stretch, with P1 hitting (`r02`-`r11`: serve, the ball over the net, P1's follow-through); the
      CPU won it (0-15 -> 0-30).
    - **P 2 s after the serve: missed again** (`103_p_after_serve`, fourth run), while Escape 2 s later
      paused (`105_escape`). The bindings are right (P is START only, `keybind_start = 'Escape,P'`). Run
      `plan6b` (build `esc1`): a **pad** START at the same moment, 2 s after the serve, is ignored too
      (`100_pad_start_after_serve`, `103_later`: no pause), and Escape 3.5 s later pauses (`105_escape1`).
      So the game itself takes no START at that moment (pad or key alike); the keys are not at fault.
      Nothing changed (to compare on the console: is START ignored right after a serve?).
    - **Escape closing the pause menu: works** (`plan6b`: Escape pauses `105_escape1`, Escape closes
      `108_escape2`, Escape pauses again `111_escape3`). Down x3 + Enter opens the EXIT MATCH box (`117_box`).
    - **The tutorials' prompts:** not run tonight (Top Spin School needs a career save path, `tour_school.txt`).

36. **Hitch hunt, boot to play, cold and warm (2026-12-19 13:12, owner's day list; build `ovl1` = main 25ee0b1,
    both run slots held).** `tests/input/cold_match.txt`: match_quick (boot, menus, venue, game settings, the court
    intro skipped, the match) then 60 s of play with A every 5 s and a snap every 10 s; `--log_hitch_ms=25`,
    `--log_first_use_pipelines`. `hcold1`: empty SDK cache, the NVIDIA driver cache off for the process; `hwarm1`:
    the same cache again.
    - **Shaders: nothing in play.** One pipeline line in the whole cold run: "early pipeline not ready at its first
      draw: built on the GPU thread in 5.0 ms", at boot (t = 0). None warm.
    - **792 (cold) / 870 (warm) frames over 25 ms, nearly all 33-35 ms:** the game's own 30 FPS scenes (the court
      fly-overs 72-89 s, the replays and close-ups between points, 110-155 s), paced by its own vblank wait
      (wait_reg_mem ~29 ms a frame). As the game runs them; not changed.
    - **Over 40 ms (cold 11, warm 14):**
      | when (script time) | frames | what the GPU thread waited for | reading |
      |---|---|---|---|
      | boot (t 0) | 1, 83-85 ms | no commands 66-72 | the game starting |
      | menu changes (5, 29, 36, 40, 48 s, after a press) | 1 each, 40-70 ms | wait_reg_mem 38-68 | the game loading the next screen |
      | game settings OK -> the match loads (72.1 s) | 6-7 in 0.6 s, 54-116 ms | no commands 60-94 | the game loading the venue (no commands submitted) |
      | in play, 110.5 / 120.5 / 140.5 / 150.5 s | 1 each, 43-55 ms | either | each 5 ms after a test `snap` (the picture copy): the test's own |
      Cold and warm alike, so none of these is a shader or cache. In play (94-162 s), apart from the frames
      right after a snap: one frame over 35.1 ms in both runs (cold, 37.7 ms at 125.0 s, an A press).
    - Left as they are: the venue load at 72 s and the menu changes are the game's own work (the guest submits
      nothing / waits on itself). To compare: how long the console's venue load hitches there.

37. **Final check, cold, boot to match, every setting at its default (2026-12-19 18:46, owner's finish list
    item 4; build `final1` = main 003c7ba, SDK c8760109; both slots; `tests/input/cold_match.txt`; each run
    on its own empty cache, the driver's cache off).** `final169`: defaults (borderless 16:9). `final219`:
    the same at 21:9 windowed 1680x720. Both reach the match and play its 60 s to the end (snaps p100-p160).
    - Shaders: 0 builds or translations of 5 ms or more, 0 held frames, in both (as `hcold1`).
    - Frames over 33 ms: 413 / 437 in 25 / 24 of 80 two-second windows: the game's 30 FPS scenes (as
      `hcold1`, 415 in 24). Over 50 ms: boot (85 ms at 16:9), menu changes (56-71 ms), the venue load
      (114-168 ms at 16:9, 124 ms at 21:9; `hcold1` 114 ms), all "no commands" / `wait_reg_mem`: the
      game's own loading. In play, nothing over 56 ms.
    - 21:9 windowed: one 2.1 s present at 5 s, before the logos (the window being made; 1.8 / 1.9 s in
      `flyon2` / `iov219` too). The game's pictures at 21:9 are its 2560x720 frame, as in every 21:9 run.
    - Not covered: 120 (smoothed) (off by default; NOTES 32), the pause rows (off; NOTES 22).

38. **RecompLauncher ready (2026-12-19 ~20:45, owner's task, _shared/RECOMPLAUNCHER-TASK.md and audit 2.3).**
    - `packaging/recomplauncher.json`: one `game` input (ISO or folder, `check.ids` 545407FF), `start`
      `topspin3.exe --ts3_setup=false`, `config` `{install}/topspin3.user.toml` with `game_path`
      `game_data_root`, 12 settings rows mirroring PC SETTINGS (window, picture shape, V-Sync, internal
      resolution, upscaling, anti-aliasing, texture filtering, frame rate 60 / 120 smoothed, FPS counter,
      button pictures, keyboard, mouse in menus; defaults = the game's), saves, folders, actions, exit
      codes. `tools/check_manifest.py` checks it against the schema (no jsonschema here: the keywords the
      schema uses, tested on the docs' examples and a broken copy) and that every key is a cvar in the build.
      No `dumps` (no Redump values yet), no `prepare`: the game builds what it lacks as it starts (37 ms,
      below), and `final1` had 0 shader builds in play on cold caches (NOTES 37).
    - Code, all only with the launcher's variables: `RECOMPLAUNCHER_DATA` is the user data root (over
      portable.txt), its `cache` the cache root; under `RECOMPLAUNCHER` a playable copy starts with no
      window first, and the setup window (Easy Setup skipped) installs in place, no shortcuts, no
      portable.txt; `RECOMPLAUNCHER_MODE=bigpicture` starts full screen (a PC SETTINGS change still wins);
      `RECOMPLAUNCHER_PAD` starts the prompts with that pad's buttons while button pictures are "device in use".
    - `tools/make_release.ps1` -> `dist/topspin3-v0.1.0-windows-x64.zip` (23.4 MB; the manifest at the top).
    - Test `rl1` (`tools/launcher_test.ps1`, build = this commit, one slot): the zip unpacked into a fresh
      `{install}`, the user file as Easy Setup writes it (the ISO, windowed), the launcher's variables, 75 s
      boot to the title. Written: `{data}` = `{install}/recompdata`: the profile (545407FF/profile, 3 files),
      the icon, the shader cache (45 MB pipelines + 0.6 MB shaders, "736 shaders and 794 pipelines added ...
      37 ms"); `{install}`: the log only. Nothing new in Documents\topspin3, %APPDATA%, %LOCALAPPDATA% or
      the temp folder; the ISO unchanged. Log: "RecompLauncher: data ..., mode desktop, pad xbox", "Input:
      now xbox (was keyboard)". The saves folder (B13E07DFF9AB6772) and achievements come with the first
      save, at the same place relative to the user data root as in `work/saves/created_player`.
    - Left for the owner: a release, the catalog listing (then the README badge), Redump `dumps` values, a run
      in the real launcher.

39. **Steam Deck, first numbers (2026-12-19 ~20:50-21:15, owner focus 20:40; build = main ba0eac0, SDK c8760109,
    under Proton 11.0-100).** Deck OLED in Gaming Mode, handheld 1280x800, stock power settings (nothing changed).
    Tools ported from FIFA Street 3: `tools/make_deck_package.ps1` -> `dist/topspin3-deck`, `tools/deck/` (push.sh
    with a tar copy of game\ - a 4 GB test copy in ~/topspin3/game, 45 s -, run.sh, remote_run.sh, monitor.sh,
    bench.sh, bench_ab.sh, steam_launch.sh for the Proton build). Script `tests/input/deck_match.txt`: cold_match
    with phases and a wait for the main menu (pressuntil START on its red footer; the white focus bar first
    matched the white intro screen, so `deckcold1` sat on the title: excluded).
    - `deckcold2`, cold (own empty cache, `MESA_SHADER_CACHE_DISABLE=true`), Roland Garros exhibition (snaps
      checked): menus 48.3 FPS (53% of 2 s windows at 60), **match 39.7 FPS, 0% at 60**, avg 25.3 ms, worst
      69 ms. Shaders: 793 pipelines prepared at start, **0 builds or translations of 5 ms or more in play, 0 held
      frames**. GPU 99-100% busy at 1600 MHz, CPU ~3.0 GHz, APU 13-17 W: GPU-bound. GPU per frame (timestamp
      buckets, `rthost_a1`): Main (the FSI draws) 23.0 ms of ~25.
    - Interleaved A/B `rthost` (2 pairs, warm caches, A = FSI default, B = `render_target_path_vulkan=host`):
      A 39.4 / 39.1, B 53.7 / 55.3 (60 held 60% / 73%): **B - A = +15.3 FPS**. Host: Main 10.6 ms, RtTransfer 6.9,
      PassEntry 4.5, CopyDump 2.3; GPU only ~800 MHz (the 15 W budget shared with a CPU at 3.2 GHz).
    - Host as it is lacks prepared pipelines: they are FSI's, so cold, host built 192 pipelines in play with 22
      held frames (`rthost_b1`). **Correction (21:40):** host does draw the player's shadow. The first reading
      ("shadow missing") came from a downscaled sheet; full-size crops (`work/snaps/rthost_b1/p100_zoom.png`) and
      Deck host p110/p120 show it, as do PC host runs `shhost1` (host), `shhost2` (+ depth_float24_convert),
      `shd32a` (+ the new SDK debug switch `vulkan_depth_unorm24_off`, the Deck's 32-bit float depth fallback on
      NVIDIA) and `shd32b`. The dim P1 badge in one snap is its fade animation.
    - Next for 60 on the Deck: pipelines prepared for the host path too, a glitch check of host vs FSI, then
      RtTransfer / PassEntry (FIFA Street 3 NOTES 15: barrier elision, CP spin under Proton, input polling) and
      the native Linux build. Nothing changed in the defaults.

40. **Toward 60 at low power on the Deck (2026-12-19 21:40-, owner: "the same level of optimization or even better
    than FIFA Street 3", i.e. a locked 60 at ~10 W).**
    - SDK switch `vulkan_fsi_amd_host` (default false): with `render_target_path_vulkan = fsi`, an AMD GPU (vendor
      0x1002) takes host render targets instead; logged. FSI stays the default everywhere else.
    - Host pipelines prepared at start: `tools/make_host_pipelines.py` writes `src/topspin3_shader_prep_host.inc`
      from the tours' `545407FF.fbo.vk.xpso` (pipelines whose shaders the main recipe lacks are left out);
      `ts3::PrepareShaders` appends them to the fbo file as it does FSI's to the fsi file. First cut: 130 from the
      Deck run `rthost` B (cache-ab-host). Full recording on the PC under way (`work/rec_host.sh`: 10 venue tours
      of 4 venues + 6 mode tours on `work/bin/deck2`, host + `vulkan_depth_unorm24_off` so the keys are the
      Deck's). `hv1` (venues 0-3): 162 first-use builds, 32 held frames, PC 51.2 FPS mean.
    - Native Linux build (as FIFA Street 3 NOTES 16): `tools/wsl_sync.sh` -> /root/ts3 in WSL Ubuntu 24.04 (sources,
      generated code and default.xex only), preset linux-amd64-relwithdebinfo with `-march=x86-64-v3` (Clang 20):
      built first time (1150 steps). `tools/make_deck_package_linux.sh` -> dist/topspin3-deck-linux (214 MB);
      `tools/deck/run_native.sh`. The SDK already has FIFA's write-watch interval map (memory_posix.cpp:244).
    - **Deck, 23:03-23:43** (lock handed over by the coordinator; deck_match, Roland Garros, interleaved A/B,
      2 pairs each, every side its own new cache, so pair 1 is a cold run; packages from main 414ca02 + the
      changes below):
      | A/B (match FPS @ mean APU power in the match) | A | B | B - A | notes |
      |---|---|---|---|---|
      | `nat`: Proton host vs native host | 51.8 @ 14.5 W / 53.6 @ 14.1 W | 52.6 @ 14.1 W / 52.0 @ 14.9 W | -0.4 +-1.7 | no gain from native (FIFA got +7.7) |
      | `fw`: native host, fence hook off vs `ts3_fence_wait_sleep_us=250` | 53.6 @ 13.8 W / 53.4 @ 13.9 W | 50.8 @ 9.9 W / 50.8 @ 11.3 W | -2.7 +-0.1 | APU 13.9 -> 10-11 W |
      | `opt`: native host vs + FIFA's GPU/input/audio options | 51.8 @ 13.6 W / 58.0 @ 14.4 W | 53.5 @ 14.2 W / 51.4 @ 13.5 W | -2.5 +-5.9 | scene noise; copies -1.2 ms |
      - **0 pipelines built in play on the host path, cold**, Proton (`nat_a1`, 129 prepared) and native after the
        fix below (`fw_a1`, `fw_b1`): 0 first-use builds >= 5 ms, 0 held frames, in this scene.
      - **Native Linux read no prepared pipelines at first** (`nat_b1`: "133 corrupted", 187 builds in play): the
        Itanium ABI packs the PipelineDescription's 45 bits of flags into 6 bytes (description 58 bytes, record
        66) where MSVC uses two 4-byte units (60 / 68). All 128 records the native run wrote equal the Proton
        records with the 2 padding bytes after description byte 42 removed and the hash recomputed; the shader
        preparation now converts on non-Windows builds (`kLocalPipelineRecordSize`).
      - **Power:** stock host runs at CPU ~3.3 GHz, GPU ~800-980 MHz, APU ~14 W, GPU 67-94% busy: the CPU takes
        the shared budget. The game's main thread is at 110% of a core: D3D's BlockOnFence step `sub_821A2500`
        (the same code as FIFA Street 3's sub_82505678) spins. New hook in `src/topspin3_power.cpp`, switches
        `ts3_fence_wait_spin_us` (200) / `ts3_fence_wait_sleep_us` (0 = stock): with 250 the main thread fell to
        34% and the APU to 10-11 W, but the CP waited 3.9 ms a frame for commands ("no commands", 0.17 ms
        stock): -2.7 FPS. Stays off. Top Spin 3 has no NtYieldExecution import (FIFA's second spin).
      - **GPU per frame, host, match** (timestamp buckets, `opt_a*`): Main 9 ms, RtTransfer 6.3 (18 a frame),
        PassEntry 4.0 (44), ResolveGap ~4, TexUpCopy 2.2, TexUpload 1.9, SMUpload 1.7, CopyDump 2.1. FIFA's
        options cut CopyDump to 0.5 and Copy by 0.4 but add 0.9 to CopyResolveFast32: ~1.2 ms net.
      - Next: why Top Spin 3 makes 18 render-target transfers a frame (format / depth-color aliasing of EDRAM)
        and 44 pass entries, on the PC (`vulkan_depth_unorm24_off` gives the Deck's formats); a steadier Deck
        scene than the AI rally (the stock side alone varied 51.8-58.0).

41. **Wide-key prompts at 16:9 and 21:9 (2026-12-19 23:20, coordinator's check after Forza 3's Enter keycap
    overlap).** Top Spin 3 draws no keycap: a key prompt is the key's name in brackets in the game's own font
    ("[ENTER]", "[BACKSPACE]", "[ESC]", NOTES 27), on the line of the words around it. 16:9 (`kp7`, `school1`,
    footers sheet `work/snaps/kp7/footers169.png`): every prompt on the text's line; gaps between prompts as
    with the console's pad pictures (player select: ~16 px, ~20 px after RANDOM, the same in `fin1_pad`).
    21:9 (`kp219`, keyboard_match, and `ckeys219`, career_keys, 1680x720 windowed, `aspect_ratio=21:9`, build
    `kp219`; sheet `work/snaps/kp219/footers219.png`): the same, nothing touching. Nothing to fix.

42. **Native Linux release (2026-12-19 23:45, owner via the coordinator: every port ships native Linux, a
    tarball and an AppImage, RECOMP_BRIEF Stage C).** Built locally only.
    - `tools/make_release_linux.sh [version]` (in WSL /root/ts3 after `tools/wsl_sync.sh` and the
      linux-amd64-relwithdebinfo build): one folder, `AppRun`, `topspin3.desktop`, an original tennis-ball icon
      (`packaging/topspin3-port.png`, `.DirIcon`), `recomplauncher.json`, README, VERSION, licences, `usr/bin/`
      (topspin3, librexruntime / librexgpu-xenos, topspin3.toml). Made: `dist/topspin3-v0.1.0-linux-x86_64.tar.gz`
      (24 MB) and `dist/topspin3-v0.1.0-linux-x86_64.AppImage` (23 MB, 23:55): a zstd SquashFS of the same folder
      behind the AppImage type-2 runtime (`tools/appimage/runtime-x86_64`, git-ignored; downloaded with the
      owner's OK from AppImage/type2-runtime "continuous", 944,632 bytes, SHA-256 617aa773...0ed98a46 = GitHub's
      digest). Unpacked with unsquashfs at the runtime's offset, the AppImage equals the tarball's folder
      (`diff -r`), `recomplauncher.json` at its root.
    - No portable.txt in the Linux release: beside the program is usr/bin (replaced by updates; read only in a
      mounted AppImage). On Linux the player's settings and the logs go where the saves go
      (`WritableFolder()`): RECOMPLAUNCHER_DATA, else beside the program with portable.txt (the Deck test
      package), else ~/.local/share/topspin3; logs as `log_file` = <that>/logs/topspin3.log. Windows unchanged.
    - Manifest: `start.program` topspin3.exe, topspin3-linux-x86_64.AppImage, AppRun (the first for the
      player's system); settings `{data}/topspin3.user.toml` and logs `{data}/logs` when `{install}/AppRun`
      exists, else `{install}/...` (Windows); `system.linux`: glibc 2.39 (built on Ubuntu 24.04; the binary
      needs GLIBC_2.38 at most), Vulkan 1.1, AVX2 (`-march=x86-64-v3`). Schema check passes.
    - Not yet run: `tools/deck/launcher_test_linux.sh` (the tarball unpacked and started as the launcher does,
      every write under recompdata) - run 00:56-00:58 (see below). Not built on an older base
      (Ubuntu 22.04 / Steam Runtime sniper): none on this PC.

43. **Host path: why it copies (2026-12-20 00:13, run `rtlog1`, build `rtlog`, match_quick, host +
    `vulkan_depth_unorm24_off`, new SDK debug switch `log_rt_transfers=4000`).**
    - Host-path recipe now 1,084 pipelines (`src/topspin3_shader_prep_host.inc`) from the 16 PC tours `hv1`-`hv10`,
      `hm1`-`hm6` (`work/rec_host.sh`; every tour reached its quit) and the Deck run `rthost` B. Built in play
      by those tours against the old 130: 89-175 per venue tour, 1-53 per mode tour. Cold check (00:28-00:40, build
      `host1083` = 1,039 stored, PC, host + unorm24_off, new empty caches): `hc1` venue tour 1 **2 builds in play
      (162 before), 1 held frame** (one pipeline no tour had met: vs 05DF68A25454EE56 ps 008C10E540EEA3D4);
      `hc2` career **0 builds, 0 held** (27 before). Both added to the recipe.
    - The ~25 transfers a frame are one cycle: the game reuses EDRAM from tile 0 for its passes at different
      MSAA and pitch, colour k_8_8_8_8 at 0t and D24S8 behind it (720t / 768t / 832t / 64t):
      `0t <16t> 2x -> 1x` (720 tiles), `64t <4t> 1x <-> 4x` depth (a small pass), `0t <16t> 1x -> 0t <13t> 1x`,
      `<13t> 1x -> 4x -> 1x` (832 tiles, colour and depth), `<13t> 1x -> <16t> 4x`, `<16t> 4x <-> 2x` (768 and 672
      tiles, twice), plus depth rebuilt from colour ("host depth from"). Each switch copies the whole region
      (colour and depth), most of them full-screen 4x MSAA: RtTransfer 6.3 ms a frame on the Deck.
    - What could remove most of them (not done): a pass that starts with a clear, or whose previous owner's
      contents were cleared by a resolve, needs no copy, only the clear in the new layout. Next: log each
      pass's first operation (resolve-clear / clear / draw) next to the transfers, to see which copies are
      read; then a switch that skips (or turns into a clear) the transfers nothing reads. Picture check
      against FSI on every venue.
    - `rtlog1` stopped ~75 s in, after the court screen: guest access violation (read of 0x73D9812C) in
      sub_82372278. Not seen before (earlier ones were sub_823653D0 in pause-menu experiments). Same build, same
      script, without the log: `cr_def1` (default) and `cr_host1` (host + unorm24_off) both reach the quit at
      97.5 s, no access violation. So not a regular fault of this build: the heavy logging's timing or an
      intermittent one. Watch for sub_82372278 in later runs.

44. **Deck, 00:53-00:59 (native package with the 1,084 host pipelines, main a05d005).**
    - `deckcold3`: cold boot to a match, native Linux, `render_target_path_vulkan=host`, its own new cache,
      `MESA_SHADER_CACHE_DISABLE=true` (the driver's own cache off too): **1,083 pipelines prepared at start,
      0 builds or translations >= 5 ms in play, 0 held frames**. Menus 52.0 FPS (71% at 60), match 53.5 FPS
      (60% at 60) at 13.3 W APU (CPU 3.34 GHz, GPU 829 MHz). Roland Garros, one scene: not every mode.
    - `tools/deck/launcher_test_linux.sh` on the release tarball (`topspin3-v0.1.0-linux-x86_64.tar.gz`), unpacked
      in ~/ts3-rltest and started from /tmp as RecompLauncher does (APPIMAGE unset, RECOMPLAUNCHER=1,
      RECOMPLAUNCHER_DATA={install}/recompdata): run 1 scripted to the main menu and quit; run 2 unscripted with
      the launcher's `{data}/topspin3.user.toml` holding game_data_root ("Setup: game ... Ready"), stopped by its
      pid after 60 s. **Written outside recompdata: nothing** (none beside the program, none in
      ~/.local/share). In recompdata: profile, user toml, icon, cache/shaders, logs/topspin3.log, snaps.

45. **Plan for the host path's copies (2026-12-20 01:05, hand-over; nothing changed yet).**
    - Where: `RenderTargetCache::ChangeOwnership` (SDK `src/graphics/pipeline/render_target/cache.cpp` ~1253) makes
      the transfer list; draws call it from `Update` (~692), resolve clears from
      `PrepareHostRenderTargetsResolveClear` (~1128 / ~1134: a resolve that clears takes the region in the resolve's
      own MSAA and format). Vulkan does the copies in `VulkanRenderTargetCache::PerformTransfersAndResolveClears`
      (`src/graphics/vulkan/render_target_cache.cpp` ~4745). `log_rt_transfers` (SDK, off) logs each transfer.
    - Idea: Top Spin 3 switches the same EDRAM between 1x / 2x / 4x and pitch 13 / 16 tiles (NOTES 43). If the
      region a transfer copies was last written by a resolve clear (no draw since), the copy carries only the clear
      value: clear the destination with it instead (same k_8_8_8_8 or D24S8 across MSAA = the same value), or skip it
      when the destination's next pass clears too. Track "cleared, value V, no draw since" per render target and
      tile range; a draw drops it. Behind a switch (default off), picture-checked against FSI on every venue and
      the Deck A/B (`bench_ab.sh` with `RUN=run_native.sh`, power in W next to each FPS).
    - First measure: add the resolve clears to `log_rt_transfers` (which tiles each clear covers, at which MSAA),
      to count how many of the ~25 copies a frame come from cleared regions.
    - Measured (01:00, run `rtlog2`, build `rtlog2` = SDK resolve clears in `log_rt_transfers`, match_quick, host +
      unorm24_off): **1,500 transfers logged, 0 resolve clears** over the whole run (it reached its quit). Top Spin 3
      never clears EDRAM through a resolve, so the copies are not of resolve-cleared regions: the idea above does
      not apply. The copies happen at draw time (`Update`). Next idea: the game probably clears each pass with a
      draw (or overwrites it whole); a draw that covers the pass's whole target with no blending and depth
      "always" + write reads nothing old, so its pass needs no copy. That needs the draw's extent at `Update`
      (the SDK's draw_util bounds) and a log of each pass's first draw state first.
    - Measured (01:03-01:05, run `rtlog3`, SDK 85e3937: `log_rt_transfers` logs the draw that made each copy):
      of 1,202 copies, **~660 (55%) are made for the game's clear**: a rectangle list of 3 indices, colour mask F,
      blend 00010001 (one / zero: no blending), depth test "always" with depth and stencil writes, scissor over
      the whole surface (640x8192 / 1040x8192 / 520x8192 / 320x8192 / 160x8192 = clamped to nothing in height).
      **~180 (15%)** before a 4-index strip with no depth test, colour mask F, no blending, 1280x720 / 256x256: a
      full-screen pass that overwrites the colour. **~30%** before draws that test depth (zfunc 3, LEQUAL, with
      writes: 1024x1024, 1280x384, 1280x336): those read the old depth, so their copies are needed.
    - So a switch that skips the copy when the draw that triggers it overwrites everything it copies would remove
      up to ~70% of them. Conditions to check per slot: colour - rectangle list or full-screen strip, colour mask
      all channels, no blending, and coverage of the whole copied range (the viewport, PA_CL_VPORT_*); depth -
      zfunc always + z write, and stencil enabled with func always, pass op replace, write mask FF (D24S8 keeps
      stencil otherwise). Default off, picture check on every venue against FSI.
    - Built (SDK 31cee483 + reject log): `rt_skip_overwritten_transfers` (default off). Runs 01:09-01:13 on the PC
      (match_quick, host + unorm24_off, builds `skipxfer` / `skipxfer2`): **0 copies skipped**. Reject log
      (`skdbg1`, 400 lines): slot 0 (depth) 136 x check 6, 60 x check 1; slot 1 (colour) 85 x check 6, 119 x check 1.
      Check 1 = not a 3-vertex rectangle list (the full-screen strips and the depth-tested draws, as expected).
      Check 6 = **the game's clear draws have the viewport transform off** (PA_CL_VTE_CNTL scale / offset
      disabled): their vertices are already in pixels, and the scissor does not limit them (8192 high). So what
      they cover is in the vertex data, not in registers. Next: read the clear rectangle's 3 vertices (its vertex
      fetch constant, from shared memory) at `Update`, or match D3D's clear shader pair (vs / ps hashes) and
      read its position constants. Not done; the switch stays off and does nothing in this state.
    - Done (01:16-01:22, build `skipxfer3`): the SDK's DrawExtentEstimator gained
      `EstimateRectangleListBounds` (runs the clear's 3 vertices through the CPU shader interpreter, as the SDK
      already does for draw heights), and the switch checks those bounds plus the scissor. PC, match_quick, host +
      unorm24_off: **~22,500 copies skipped** in `skon3`. Clears it refuses (`skdbg3` log) cover only part of the
      copied range (e.g. x 960..1024 of 0..1040, or 0..480 of 0..520): rightly kept.
    - Pictures (16 snaps, menus to match): switch off vs off (`skoff1` vs `rtlog3`) = 0 px differ on all 10 menu
      snaps; on vs off 0-12,441 px >24, and **on vs on (`skdbg3` vs `skon3`) differs as much, in the same places**
      (spinning globe, sliding venue panels, curtain, selector): a timing shift, not a drawing change (that
      would repeat in every run). Match snaps differ ~100k-700k px between any two runs (rally play varies).
      Side-by-side of 068_court: `work/skip_068_court_cmp.png` - nothing wrong to see.
    - PC GPU (avg of the last 20 profile lines, us/frame): RtTransfer 245 -> 187, PassEntry 48 -> 34, Main 2770 ->
      2108. The PC GPU is fast; the test that matters is the Deck (RtTransfer 6.3 ms there): next, A/B on the
      native build when the Deck is free, then the venue tours' pictures against FSI.

46. **Deck A/B of `rt_skip_overwritten_transfers` (01:49-, native, host) - first try void; menu-mouse bug fixed.**
    - `skip` (2 pairs, 01:50-02:00): all four runs showed 60.0 FPS at 10.9-11.9 W, but **none reached a match**:
      A runs ended in Tournament -> Load, B runs at the career "no created player" warning (snaps 040-p160).
      The script's first A press landed on Career / Tournament instead of Exhibition. A run with the pad backend
      off (`skipnopad1`, `--input_backend=xinput`) did the same, so it was not the pad.
    - Cause: the port's menu mouse (`ts3_menu_mouse`, src/topspin3_mouse.cpp). `last_px` started at -1, so the
      first pointer position it saw counted as a move, and the focus went to the row under a pointer nobody
      touched (on the Deck the pointer rests where the last program left it). A player could hit this on the PC
      too (game started with the mouse over the window). Fixed (main, "Menu mouse: a pointer resting on a row"):
      the first position seen is not a move. Numbers from `skip` are not used.
    - `skip2` (2 pairs, 02:07-02:17, native, host, deck_match, menu-mouse fix in; all four reached the match,
      Roland Garros clay in p150):

      | run | FPS | 60 held | APU W | RtTransfer ms | PassEntry ms | Main ms | ResolveGap ms |
      |---|---|---|---|---|---|---|---|
      | A1 off | 51.5 | 63% | 14.6 | 6.22 | 3.92 | 9.80 | 4.02 |
      | B1 on  | 51.6 | 60% | 14.3 | 4.88 | 2.88 | 9.51 | 4.93 |
      | A2 off | 52.0 | 60% | 13.9 | 6.22 | 3.93 | 9.57 | 4.00 |
      | B2 on  | 53.4 | 67% | 15.0 | 4.88 | 2.88 | 9.73 | 4.49 |

      B - A = **+0.75 +- 0.92 FPS** (within noise), power unchanged (14.25 vs 14.65 W mean). The switch takes
      **~2.4 ms of GPU work off each frame** (copies -1.34, pass entries -1.04), but the GPU's idle gap
      (ResolveGap) grows by about as much: the frame is not held back by GPU work alone. Next: what the GPU waits
      for in that gap (CPU-side submission / resolve waits). Switch stays off until the venue picture check.

47. **What the Deck's GPU waits on (02:18-, after NOTES 46).**
    - Deck `skip2` match, per frame: GPU span 19.08 ms (off) / 19.07 ms (on) at 51.8 FPS (19.3 ms a frame); the
      bucket times add up to 36.3 / 34.0 ms, so **buckets overlap** (the GPU runs them at once) and a bucket's
      drop is not a frame's drop: the skipped copies were off the critical path. Command-processor thread per
      frame: `wait_reg_mem` 6.81 / 6.43 ms (the game waiting for a GPU write), no commands 0.16 / 0.22, submit
      2.12 / 2.11 ms (replay 1.30, vkQueueSubmit 0.62), swap 0.56; 12 submissions a frame.
    - `ResolveGap` is not idle-by-definition: it is the GPU time from a resolve's end to the next timed point,
      so it holds any GPU wait between submissions after a resolve.
    - PC trace (run `trace1`, build `skipxfer3`, host + unorm24_off, match_quick, `vulkan_gpu_timestamp_trace_frames=3`
      + `vulkan_gpu_timestamp_per_draw` set by the script at 89 s; new `tools/trace_report.py`): 3 frames,
      span 15.9-17.1 ms, ~1,340 intervals, idle outside any interval 10 us. Main 1.4-1.8 ms (1,144 draws), one
      **ResolveGap of 13.0 ms right after a CopyResolveFull32** (index 715 of 1,354); the GPU does ~1.9 ms, waits
      13 ms, then ~1 ms. On the PC that wait is the 60 Hz pacing. Costliest draws (3 frames): vs 31A2FE40 / ps
      E8734C7D 966 us (24 draws), vs 0A6D1DD7 / ps 2E372EA2 824 us (15), vs 29429549 / ps 45D5E59E 544 us (276).
    - Next, on the Deck (`tests/input/deck_match_trace.txt` = deck_match + the same trace after snap p120): if the
      Deck shows a GPU wait after a resolve while the CP thread sits in `wait_reg_mem`, the frame is serial
      (GPU part 1 -> CPU sees the write -> CPU records part 2); the fix is then on the CPU side of that wait.
    - **Deck trace (`decktrace1`, 02:26-02:30, native, host, deck_match_trace, Roland Garros match): the GPU is
      busy the whole frame.** 3 frames, span 17.95 / 14.63 / 16.70 ms, **idle inside the span 3 us each** (time
      not inside any timed interval), ~1,330 intervals. Unions per bucket (us; buckets also overlap each other,
      so they add up past the span): Main 8,214-11,271 (1,114 draws), RtTransfer 5,151-5,231 (18), PassEntry
      3,900-3,927 (46-47), CopyDump ~2,040, TexUpCopy ~2,080, TexUpload ~1,710, SMUpload 1,450-1,800, Copy ~1,180,
      CopyResolveFast32 ~1,110, Depth ~880, ResolveGap 799-5,065. Per-draw timestamps slow the GPU a little, so
      these are upper bounds.
    - Per-thread CPU in the `skip2` match (monitor, % of a core): game main thread 110% (spins in D3D's
      BlockOnFence `sub_821A2500`, NOTES 40), **GPU command thread 78%** (waits 6.8 ms a frame in wait_reg_mem
      for the GPU), the rest < 15%. So unlike Forza 3 (command thread at its limit, SDK-FIXES), Top Spin 3 on
      the Deck is **GPU-bound**: the command thread is ahead and waits for the GPU. Forza's command-thread fixes
      should cut CPU (watts) here, not frame time; A/B them anyway when they land.
    - Costliest draws on the Deck (3 frames, summed, overlapping): vs 5D7BF2E0 / ps FFB149AF 66.5 ms (270
      draws), vs 941874E6 / ps D9CA66FA 36.7 ms (162), vs 65CD73EF / ps F198F54E 36.4 ms (552), vs 1CE57A0F / ps
      AE10BB67 29.9 ms (570), vs C049A8C9 / ps 2E372EA2 18.7 ms (144). Next: find what those are (snap with each
      pair skipped, PC) and what makes them costly on RADV; and why taking 2.4 ms of copies away did not shorten
      a GPU-bound frame (the copies may sit in a part of the frame that waits on a barrier anyway).
    - Added for stack sampling: `TS3_ALLOW_PTRACE=1` (Linux, off unless set) and `tools/deck/stacksample.sh`
      (from Forza 3). Not used yet: the trace already shows the CPU is not the limit.

48. **Where the Deck's "match 51-55 FPS" comes from: the game's own 30 FPS close-ups (2026-12-20 03:00-04:45,
    DeepSeek session).** Native build, host render targets, Deck OLED 1280x800 stock power, all runs on the 4090 PC
    only where named.
    - **The slow seconds are not gameplay.** New script `tests/input/deck_match_q.txt` = `deck_match.txt` with a
      snap every 0.5 s after the match starts; run `snapmap1` (native, host, `--log_hitch_ms=26`): the 33.3 ms
      stretches (04:31:54.2-58.1, 04:32:08.8-13.1) are snaps 013-020: the player close-up with the crowd behind and
      `[W] TO REPLAY`, then the players walking back. The 60 FPS stretches (009-012, 021-024, ...) are the baseline
      gameplay view. That is NOTES 12's finding (the game waits two vblanks on purpose in close-ups), now matched
      to picture.
    - **Proof it is the game's pacing, not our cost:** `diagskipall` (answer `--debug_skip_draws_ps='*'`, all draws
      skipped, `debug_log_frame_timing=100000`): the same two 30 FPS clusters, with GPU work **1.5 ms of each
      33.3 ms** and `wait_reg_mem` 26.4 ms a frame (`thread_cpu` 6.7 ms, `no_commands` 0.03 ms): the command stream
      waits two vblanks. So no amount of GPU or draw work changes those seconds; they are 30 FPS on the console's
      design too (owner/console footage check still open, NOTES 12).
    - **Gameplay frames (60 FPS windows, `framet2`, build = main 49d7460 + only debug cvars):** interval median
      16.66 ms, GPU span 16.65 ms, **GPU busy median 12.40 ms (p90 12.88)**, 12-13 submissions, CP thread CPU
      13.40 ms, `wait_reg_mem` 3.20 ms, submit 1.96 ms, draws ~1,190, copies 10, texture loads 15.5, 512-656 KB
      uploaded; worst frame 17.6 ms, 0 frames > 33 ms in every 60 FPS window. GPU idle 4.2 ms a frame: gameplay is
      locked 60 with headroom. The 30 FPS close-up frames: GPU busy median 18.2 ms (so they render 1.5x the
      gameplay work: extra passes/resolves for the close-up), CP thread CPU 14.9 ms, `wait_reg_mem` 18.0 ms.
    - **`bench_ab.sh`'s match FPS mixes both** (63-68% of 2 s windows at 60): it under-reports gameplay. Use the
      per-window `[frame stats]` (or a gameplay-only metric) for this game from now on; the 51-55 FPS "match"
      figure in NOTES 44/46/47 and DEEPSEEK-HANDOFF is not a gameplay frame rate.
    - **GPU cost of a gameplay frame** (`skip` diagnostics, same instrumentation): skipping all draws drops busy
      from 12.4 to 1.1 ms (copies/resolves floor 1.1 ms); skipping the crowd shaders F198F54E/AE10BB67 (368 draws,
      the spectators vanish from the stand) leaves busy at 12.16 vs 12.46 ms; skipping vs 5D7BF2E0/ps FFB149AF +
      vs 941874E6/ps D9CA66FA (144 draws, no visible change in snap 094_m02) was +0.1 FPS and GPU clock +86 MHz
      (type0 A/B below). The costliest-pair ranking from NOTES 47 is unreliable: in per-draw traces ~28 draws in
      the 8104-8147 us band all get the same end timestamp (8845-8856 us), so their summed durations are an
      artefact.
    - **Forza 3's `gpu_batch_type0_writes`** cherry-picked onto `topspin3` (`bf850c67`; cvar block conflict kept
      `frame_interpolation`'s cvars, `debug_log_shader_loads` not taken). Deck A/B `type0` (native, host, 2 pairs,
      cache-sk): A 51.8 fps @13.9 W (GPU 948 MHz) / 55.3 @13.9 (837); B on 53.4 @14.0 (842) / 51.9 @14.4 (956):
      B-A -0.90 +-3.54 FPS (scene noise). Not a win for Top Spin 3; off.
    - **Texture reloads that are byte-identical** (new SDK debug cvars in this session, all default off):
      `debug_log_frame_timing` now also logs `[frame buckets]` per frame; `debug_log_texture_loads` logs each load
      with hashes of the guest bytes; `debug_log_texture_invalidations` logs watch invalidations (CPU or GPU);
      frame summaries list up to 24 resolves. Findings: every other rendered frame the game's CPU invalidates
      ~13 (gameplay) to ~28 (close-up) compressed DXT1/CTX1/DXT4_5 textures and the SDK reloads them, but their
      byte content is identical on every load (65 textures in a match, 1 distinct hash each; render targets show
      constant guest-RAM hashes because the GPU writes the Vulkan buffer, so they are excluded by the feature).
      New SDK switch `texture_skip_unchanged_reloads` (default off): keeps a snapshot of the last upload for
      textures loaded more than once, never for GPU-written parts; on an outdated part whose guest bytes memcmp
      equal it re-arms the watch and skips the reload. Deck `skipc1` (on) vs `framet2` (off): fast-frame loads
      15.5 -> 9.0 (only the render-target loads remain), close-up loads 30.5 -> 15.1, GPU busy fast 12.50 -> 12.05
      ms, close-up 18.13 -> 17.73 ms, CP thread CPU 13.40 -> 13.20 ms, submit 1.96 -> 1.85 ms; FPS unchanged
      (gameplay 60 either way, close-ups 30 by design). Not needed for Top Spin 3; stays off (may help other
      ports; needs a picture check there before use). PC A/B `skippc_a`/`skippc_b` (host + unorm24_off,
      match_quick): 200 skips logged in 97 s, no errors; menu snaps differ only by animation timing as usual.
    - **Stack sample** `ss1` (`TS3_ALLOW_PTRACE=1`, 80 samples in a match): Main XThread mostly in D3D's
      BlockOnFence spin `sub_821A2500` (callers `sub_8219BCB8`/`sub_821A3860`/`sub_822225E8`, sometimes
      `sub_82372C90`), GPU Commands thread busiest in `ExecutePacketType3_WAIT_REG_MEM`, `UpdateBindings`/
      `IssueDraw` and `WriteRegister` (type 0). No new CPU hot spot beyond what NOTES 40/47 already name.

49. **Fetch-skip + bind/descriptor reuse flags on by default, and the power push (2026-12-20 12:15-, DeepSeek
    session, native, host).** The four existing SDK Vulkan flags from Forza's work are now on by default on
    `topspin3` (SDK `199274f3`): `gpu_skip_unchanged_fetch_constant_writes`, `vulkan_reuse_unchanged_draw_bindings`,
    `vulkan_reuse_transient_texture_descriptors`, `vulkan_push_constants_descriptors`.
    - Deck A/B (bench_ab, deck_match, cache-sk, 1 pair each): `ts3opt1`: A 53.3 FPS / 67% windows at 60 /
      14.0 W, B **55.8 / 77% / 14.7 W** (CPU 3.26 vs 3.30 GHz, GPU 868 vs 982 MHz); `ts3opt2`: A 54.8 / 67% /
      13.6 W, B **55.8 / 80% / 13.6 W**. Direction consistent: fewer missed-60 windows, same power class.
    - `gpu_command_thread_cpu=0` on top (`ts3opt3`): 51.9 vs 53.5 FPS, 67% both, 14.5 vs 13.9 W: no gain for
      Top Spin 3 (unlike Forza), not enabled.
    - Defaults run `ts3final1` (no flags, host): match 55.7 FPS, 73% of 2 s windows at 60, APU **13.4 W**
      (CPU 3.33 GHz, GPU 977 MHz); menus 52.1 FPS / 71% (loads). Before the flags: 51.4-53.5 FPS / 63-68% /
      13.9-14.5 W. Gameplay windows stay locked 60; the 30 FPS windows are the game's own close-ups (NOTES 48).
    - **Power push (fence-wait sleep, host, new defaults; bench_ab, 1 pair each):** existing `ts3_fence_wait_sleep_us`
      (0 = stock spin). Sleep 100 us (`ts3pwr1`): A 53.4 FPS / 67% / CPU 3339 MHz / 13.9 W, B **53.8 / 67% /
      3044 MHz / 11.8 W** (GPU 846 vs 956 MHz). Sleep 150 us (`ts3pwr3`): A 51.6 / 63% / 13.9 W, B **53.5 /
      60% / 2998 MHz / 11.3 W**. Sleep 250 us (`ts3pwr2`): A 51.8 / 63% / 13.2 W, B 52.9 / **47%** / 3056 MHz /
      11.8 W: too much, gameplay misses 60 (matches the old NOTES 40 finding). 100-150 us cut 2-2.6 W with no
      lost frames; 100 us keeps 60-held exactly. **Default set to 100 us** (0 restores stock spin).
    - **`gpu_fast_state_register_writes`** ported to `topspin3` (off by default): Deck A/B `ts3fast1` on top of the
      new defaults: 51.9 vs 51.9 FPS, 63% vs 60%, 14.2 vs 13.9 W: no gain for Top Spin 3, stays off.
    - Defaults run `ts3final2` (sleep 100 us default, no flags, host): **APU 10.7 W in the match** (CPU 2933 MHz,
      GPU 911 MHz), 45 of 72 2 s windows at 59.5+ FPS, all gameplay stretches 60.0 FPS / 16.67 ms; the rest are the
      game's own 30 FPS close-ups (14 windows in this run vs 9 in final1) and transition windows (12). 60-type
      windows average the same in both final runs (58.2 FPS). The lower overall match FPS vs final1 (51.8 vs 55.7)
      is this run's larger share of close-up windows, not a regression; the A/B pair had 60-held 67% both.
    - PC check (`ts3pc1`, FSI path, defaults): 52.7 FPS mean over the last 25 windows, no errors. PC A/B of
      sleep 0 vs the 100 us default (`ts3pc_s0`/`ts3pc_h0`/`ts3pc_h100`, `match_quick_plain`, 25 two-second
      windows): FSI sleep 0 52.3 FPS / 16 windows at 59.5+, sleep 100 52.7 / 17; host sleep 0 53.5 / 18, sleep
      100 52.9 / 17; median ms 16.67 and worst frames within noise in all four: 100 us default does not hurt
      the PC.
    - PC VRAM baseline (`ts3_vram1`, 13:44, `match_quick_plain`, PC defaults = FSI path, 4K display, 1280x720
      internal): dedicated VRAM peak **580 MB** (median 393), shared peak 141 MB, working set max 1829 MB,
      private max 2506 MB. Much lower than Forza (1.38 GB, host/FBO path) because the FSI path keeps no host
      render-target images.
    - PC 120 (smoothed) check (`ts3pc120`, 15:31, `match_quick_plain` + `--frame_interpolation=true`, 4K/120 Hz
      display): the option runs (NOTES 32 already proved the interpolation) and `[frame cpu]` intervals over the
      last 1200 frames averaged **9.68 ms (~103 FPS)**, median 9.74 ms, p10 6.0, p90 14.2; 475 frames under
      9 ms, 472 in 10-16 ms: the smoothed presents are uneven in play (two presents per guest frame at 120 Hz
      plus jitter), not a locked 120. No change made.

50. **PC 120 (smoothed): a locked 60 FPS guest and 120 presents a second, evenly spaced (2026-12-20 19:00-19:45,
    PC, 3840x2160@165 Hz desktop, FSI path; SDK `2ae6435c`).**
    - **What was wrong.** (a) The exact frame was presented half a guest frame after the guest's swap packet
      arrived (`now`), and the in-between replay + present took 2.5-3 ms before it, so in play the two presents
      came **6.0 / 10.7 ms** apart (the `[frame cpu]` 6.0/10.5 pattern of the 15:31 run). (b) The wait for the
      exact present ran on the GPU command processor thread inside the swap packet, so the guest's next frame
      waited for it: `[frame stats]` in the point gameplay showed swap 8.3-12 ms, **45 FPS** (22 ms frames)
      with the new default flags, and because the wait was `0.5 x measured interval`, missing one vblank grew
      the wait and locked the game at 45 FPS for good. The 15:31 "9.68 ms" mean also mixed the game's own
      30 FPS close-ups with play. (The four default Vulkan reuse/fetch-skip flags from NOTES 49 had already
      helped the old path 45 -> 57-58 FPS: `ts3pc120A`.)
    - **Fix (SDK `2ae6435c`, topspin3).** New `frame_interpolation_deferred_present` (default ON; `false` = the
      old wait on the CP thread): the CP submits the exact frame's GPU work at once and gives the presenter
      its due time; `Presenter::PresentDelayThread` waits until due (sleep, then spin the last ~1 ms) and
      paints it on its own thread (or asks the UI thread when UI drawers are active); the hold in
      `ConsumeGuestOutput` stops any other paint (UI ticks) taking the exact output early. The due time is
      half a whole guest frame (of `video_mode_refresh_rate`) after the in-between present was **submitted**,
      so a late guest frame cannot stretch it (`frame_interpolation_even_presents`, implied). Only Vulkan
      forwards the time (`SupportsDeferredPresent`), so D3D12 keeps the old behaviour. New debug log
      `presenter_paint_cadence_log` (actual swapchain presents that took a new output: avg/sd/jitter/max and
      a histogram per 600).
    - **PC A/B (`work/match_120_dwell.txt`, to the point + 20 s of play, both slots held, `match_120_dwell`):**
      - switch off (`ts3pc120L1`): gameplay **45.0-45.8 FPS**, swap 11.5 ms, paint jitter **5.0-5.7 ms**.
      - defaults (`ts3pc120K1/K2`): gameplay **60.0 FPS** (avg 16.66-16.67 ms, worst 18.9-21.1 ms, K2 had 0
        frames > 33 ms), swap 5.2-5.4 ms, CP `no commands` 6.2-6.6 ms (the guest sets the pace now);
        `present-paint cadence` in play: **avg 8.33 ms (120.0/s), sd 0.72, jitter 0.72, max 12.3 ms**; of 600
        presents 50-55 under 7.5 ms, 465-496 in 7.5-9, 52-78 in 9-11, 2-4 in 11-15, **0 at 15 ms or more**.
      - The 30 FPS close-up stays 30 FPS / 33.33 ms by the game's design (presents 16.67 ms apart = 60/s); the
        transition into it is now 57-60 FPS (was 48-38).
      - Default path (`ts3pc120L0`, interpolation off): 60.0 in play, 30.0 in the close-ups, 0 errors.
      - Tried and not used: the anchored wait **without** the deferred present (`ts3pc120G_B/C`: 27-33 FPS):
        the CP still waits on the guest's critical path and a late frame rounds up to 2 guest frames' wait.
    - Remaining wobble is +-0.4 ms frame to frame (the guest's own vblank-work jitter moves the in-between
      present); the pair spacing itself is the due time.
    - **The display here:** LG ULTRAGEAR+ 32" (GSM7857) at 3840x2160@165 Hz, EDID 48-165 Hz range and a
      DisplayID VRR block; 165 Hz cannot show 120/s evenly on a fixed refresh (6.06 ms grid: 1, 1, 2
      refreshes). A DWM vblank probe (`work/dwm_probe.ps1`, qpcVBlank cadence) stayed at 165.05 Hz with
      `--present_variable_refresh=true` too, so VRR is not active on this desktop; the presents are computed
      and submitted evenly, a 120/240 Hz display or active VRR shows them evenly.
    - **Gameplay-only Deck metric (the open tooling item):** `tools/frame_stats.py` now prints, for a phase
      that has the game's 30 FPS close-ups, `gameplay only: fps / avg / worst / held (n of N x 2 s; close-ups,
      transitions); locked-60 gameplay % of the phase` (2 s windows < 34.5 FPS = close-ups, >= 40 = gameplay,
      between = transitions), and `tools/deck/bench_ab.sh` shows `gameplay X fps / 60 held Y% / locked-60 Z%`
      per run. Checked on `cput1` and `ts3final1` (match 55.7 FPS overall; gameplay only 57.5 FPS, 79% of 28
      windows held, 2 close-ups).
    - Note: `frame_interpolation` itself is still off by default (60 console default); the Deck's 60 Hz gate
      relies on `DisplayRefreshHz()`, which is 0 on Linux (no DWM) - the option is a PC option.

51. **PC performance: host render-target path by default, and 120 (smoothed) draws a frame twice instead of
    three times (2026-12-20 20:30-21:15; SDK `topspin3` `1d442e0c`, main commit "Top Spin 3: performance -
    host render targets by default, 120 smoothed captures the exact frame").**
    - Setup: RTX 4090 + Ryzen 9 9950X3D, 27" Dell U2725QE at 3840x2160@120 Hz, game borderless 4K output,
      720p internal unless noted, sampled in a match point (`work/match_120_dwell.txt`); idle desktop
      4K/120 Hz: 41 W GPU, 36 W CPU package. Tools: `work/meas_sampler.ps1` (nvidia-smi power/util, process
      CPU time, RAPL package power), `work/meas_analyze.py`, logs `work/meas/*.csv`.
    - **Where it started** (gameplay, 60 FPS unless noted): FSI path 34% GPU busy / 89 W / 0.93 cores /
      48.6 W package; host path 21% / 87 W / 0.94 / 48.6; FSI + 120 smoothed 70% / 139 W / 1.22 / 53.0;
      host + 120 smoothed 39% / 127 W / 1.22 / 53.0; FSI 4K internal (3x) 69% / 184 W / 0.95 / 48.5; host 4K
      internal 56% / 166 W / 1.06 / 48.9.
    - **Host path is now the PC default** (`config/topspin3.runtime.toml`: `render_target_path_vulkan = 'host'`;
      `'fsi'` stays as the 1:1 reference option): GPU busy -40% at 60 FPS, -45% at 120 smoothed, 120 smoothed
      139 -> 127 W, 4K internal 184 -> 166 W; +0.1 GB VRAM at 720p. Picture check `ts3par_fsi` vs
      `ts3par_host` (`match_120_dwell`, 13 snaps: main menu, setup, venue selection, close-ups): all UI text,
      panels and static art pixel-identical, diffs are animation phases only (clouds, players, camera); the
      shadow check on the PC host path was NOTES 39 (`shhost*`). Host is the Deck's path as well.
    - **120 (smoothed): the exact frame is captured instead of replayed** (SDK `frame_interpolation_capture_exact`,
      default ON). The guest's own draws leave the exact frame in the render targets and frontbuffer; at the
      swap, before the in-between replay, the frame is captured into the presenter's held output (4th guest
      output slot `kGuestOutputHeldIndex`, `RefreshGuestOutput(..., hold_output = true)`,
      `ScheduleHeldGuestOutput(due)`), then only the in-between frame is replayed and presented, and
      `PresentDelayThread` paints the captured exact frame half a guest frame after it. On Windows borderless
      the composited FIFO path paints from the UI thread (implicit vsync), so `ConsumeGuestOutput` takes the
      held output on the UI-thread paint the delay thread requests (it paints an unpainted mailbox output
      first if there is one). The render targets stay as the in-between replay left them (the exact replay
      used to redraw the frame over that state): `match_quick_plain` snaps 089/094/097 and the dwell run's
      court, close-up and HUD look clean (no ghosting, shadows and HUD right). `frame_interpolation_capture_exact=false`
      restores the two-replay flow.
    - **A/B, host + 120 smoothed, same script:** two replays 39% GPU busy / 127.1 W / 1.22 cores / 53.0 W
      package / swap 5.5 ms / present jitter 0.72 ms; capture-exact 32% / 96.2 W / 1.15 cores / 52.1 W /
      swap 3.1 ms / present jitter 0.19 ms, 60.0 FPS. **Defaults runs** (`ts3fin60b` = no flags; `ts3fin120b`
      = `--frame_interpolation=true` only): 60 FPS default: host path, 60.0 FPS, 21% GPU, 87.1 W, 1.00 cores,
      49.2 W package. 120 smoothed: **60.0 FPS, 32% GPU busy, 94.0 W GPU board power (41 W idle -> +53 W),
      1.07 cores (3.3%), 51.9 W CPU package, 2.77 GB VRAM; presents 8.33 ms avg, sd 0.16-0.40, jitter
      0.08-0.17 ms, 582-596 of 600 in 7.5-9 ms, 0 at 15+ ms**; 0 errors. The 4K 120 smoothed option is now
      within ~7 W of the 60 FPS default's GPU power (87 W) and ~22 W below where it started (139 W FSI,
      127 W host).
    - Still left for lower-end hardware: ~1,200 draws per guest frame on the single command-processor thread
      (draw merging / culling, cached replay command buffers, a worker thread: 13.4 ms/frame on the Deck's
      CP thread), and the 4K present blit. 85-90 W is the 4090's P0 floor at 2.5-2.8 GHz for any 3D load.

52. **Owner's list 2026-12-21: menu OPTIONS flash fixed, PERFORMANCE OVERLAY on the first DISPLAY page, pause-menu
    rows on, PC SETTINGS overlay from the pause menu, FXAA row removed; 120 smoothed rate-switch spacing; 120
    audience and sinking-opponent checks.** Runs `ts3dec21a` (pages), `ts3dec21pages`/`ts3f_pages` (after), `ts3dec21pause2`/`ts3f_pause` (`ts3dec21ovl`), `ts3dec21draw`, `ts3winA/B/C`, `ts3f120`, `ts3play_host`/`ts3play_fsi`;
    RTX 4090, 27" Dell 3840x2160@120 Hz, defaults unless noted. Scripts `tests/input/pc_settings_open.txt` (pages)
    and `tests/input/pc_pause_rows.txt` (pause rows). SDK changes `c9f4e871`; all hot-path runs 0 errors.
    - **The split second of stock OPTIONS when opening a PC SETTINGS category** (owner: "defaults to the options
      for a second showing a split second of the options"): pressing A on a category runs the game's own OPTIONS
      open action (`$SMainMenu.A6234`); its slide takes ~1 s and the Lua step `__Action_177` (which ran
      `TS3PcShowPage`, filling the page) only fires at its end, so the stock OPTIONS rows (AUDIO OPTIONS, SPEED
      UNITS, CREDITS, ...) were shown for that second (`ts3dec21a` log: A on DISPLAY at 41.0 s, `page 1` and the
      page's values at 41.97 s). Now `kPcSettingsLua` **prefills the OPTIONS rows** with the focused category's
      first page while the categories are shown: `TS3PcSettings` saves the stock rows (`saveOpt()`) and calls
      `prefill(1)` after `TS3PcShowCats()`; `TS3PcCatMove` prefills on every Up/Down; `restorePrefill()` (after
      backing out of a page, in `TS3PcLater` and the `__Action_110` wrapper) restores the stock rows, saves them
      again and prefills the category; `TS3PcShowPage` no longer saves the rows, `TS3PcExit` restores them.
      `ts3f_pages`: `041_open_a..g` (41.0-42.3 s, 150 ms apart) show SCREEN MODE / DISPLAY / REFRESH RATE /
      PERFORMANCE OVERLAY from the first frame of the slide (previously stock options for ~1 s), `051_open_a..e`
      the same for GRAPHICS; the real OPTIONS later still shows MPH/TV/YES/NORMAL (`ts3dec21pages` 058).
    - **Performance overlay setting not found**: it was the 6th DISPLAY row and only 4 show (needed two Down
      presses). `PcPages()` now moves `fps_counter` to the 4th row: SCREEN MODE, DISPLAY, REFRESH RATE,
      PERFORMANCE OVERLAY (Off / Basic / Advanced), then VSYNC, PICTURE SHAPE; `hint()` appends the range to the
      bar while rows are hidden: `PC SETTINGS - DISPLAY  (1-4 OF 6)` (`ts3f_pages` 043, 046).
    - **Pause menu: PC SETTINGS and EXIT GAME now on by default** (`ts3_pc_pause_rows`, `ts3_pause_rows_own`,
      `ts3_pause_rows_borrow` = true). `ts3dec21pause2` / `ts3f_pause` 001-006: under EXIT MATCH the two rows draw
      with the borrowed never-shown arrow text objects of RESUME MATCH / EXIT MATCH (labels; no white bars: the
      panel's four bars are four single-geometry meshes and copies don't draw, NOTES 22), their focus mark draws,
      Up/Down reaches them, **EXIT GAME** opens the game's WARNING "Are you sure you want to exit?" box (ENTER OK /
      BACKSPACE CANCEL; B cancels - answer 1371193412 - and the pause menu stays). The footer line moves two rows
      down for every SInGame patch (its text node, not only with `ts3_pause_rows_panel`), so `[P] RESUME
      [BACKSPACE] BACK` is clear of EXIT GAME. Cost of the borrow: a small blue arrow picture shows at EXIT MATCH's
      left edge (the borrowed arrow node); the text sits on the court below the panel. **PC SETTINGS** prints
      `ts3:settings` -> the SDK's in-game overlay (`OpenPcSettings`: LauncherDialog `in_game`, tabs DISPLAY /
      GRAPHICS / PERFORMANCE / AUDIO / CONTROLS, RESTORE DEFAULTS / QUIT GAME / BACK TO GAME) over the paused
      court (`ts3f_pause` present captures `present_000000`..`present_004814`, `ts3dec21ovl`); its footer says the
      frame rate (60 / 120 smoothed) and keyboard/mouse options are in the main menu's PC SETTINGS. SDK:
      `LauncherDialog::Options::hide_frame_rate` and `hide_anti_aliasing`, set by Top Spin 3 (the video-mode rate
      above 60 plays this game fast; the FXAA row was removed, NOTES 23/32). On close the app rebuilds the
      `SettingsModel` (`CreatePcSettingsModel` in `topspin3_app.h`) so the game-drawn main-menu pages see what the
      overlay changed. Not checked: closing the overlay with a real pad/keyboard (the scripted virtual pad doesn't
      reach SDL).
    - **Anti-aliasing**: the FXAA row (model row `anti_aliasing`, the present pass's `swap_post_effect`) is left
      out of the GRAPHICS page (`ts3f_pages` 052: INTERNAL RESOLUTION, TEXTURE FILTERING, UPSCALING, SHARPENING).
      **MSAA 2x / 4x / 6x / 8x choices are not implemented**: the game itself draws its 3D passes with guest MSAA
      (new debug log `vulkan_debug_log_msaa_samples`, run `ts3dec21draw`: in play ~2x 40k, 1x 6k, 4x 2k render
      passes/s, ~600 of ~1,200 draws at 2x; venue/match intros 2x ~125k/s), and overriding the host sample count
      under the guest EDRAM layouts needs the dump / ownership-transfer / resolve shaders reworked for other sample
      counts (and Vulkan has no 6x sample count). Internal resolution remains the supersampling control.
    - **120 (smoothed): audience check and rate-switch spacing** (owner: "flickering at 120fps ... the audience at
      120fps is making everything flicker and weird"). New debug log `frame_interpolation_debug_draws=N` (GPU/Debug;
      `ts3dec21draw`, 4 frames): the audience is drawn by two pixel shaders (`305916BC264FD25F`,
      `6DADA39802251098`; 306+340 draws in a play frame, 598 in a crowd close-up, ~50-70 each in play when only the
      far stands are in view). Their per-person 48-write draws change 11 constants (two shared transform sets,
      smooth: e.g. 8.43257 -> 8.44606); the 336-416-write batch draws change ~250 constants (maxrel 0.03-0.28,
      smooth transforms); 100 % matched, jumped only when a constant jumps > 50 %. Content check: `ts3winC`
      (`frame_interpolation_exact=true`, windowed 1080p, 10-present bursts) has every in-between replay
      **pixel-identical** to that frame's exact output (diff 0.00 on every pair); `ts3winA` (defaults, blended
      in-betweens + capture exact) bursts: in-between and exact frames alternate in pairs, the blended crowd and
      player frames are clean (diff heat maps show only motion outlines, no garbled sprites); the `snap` callback
      (`CaptureGuestOutput`) takes the mailbox (in-between) output at 120, and the in-play / crowd close-up snaps
      (`ts3dec120A2` 087-104) are clean as well. So no content fault was found in the in-between audience frames.
      A timing fix went in for the switches between 60 FPS play and the game's 30 FPS close-ups (the crowd shots):
      the exact present's half-frame spacing was computed from the 0.1-smoothed swap interval, so the first frames
      at the new rate kept the old spacing and the exact present could land after the next frame's in-between one.
      `InterpSwap` now uses the last measured swap interval (`interp_last_delta_ms_`) for
      `round(delta / guest_ms)` in both paths. `ts3f120` (`match_120_dwell`, defaults + `presenter_paint_cadence_log`):
      gameplay 60.0 FPS (0 > 33 ms in the last windows); play cadence windows avg 8.33-8.35 ms, sd 0.03-0.57,
      jitter 0.04-0.37; windows mixing the 30 FPS close-ups avg 11-15 ms with 15+ counts = 16.67 ms presents there,
      jitter 0.68-0.83 (was 0.85-1.08). Not reproduced: a flicker in the audience itself; to hear from the owner:
      does it remain with this build, in 60 (console) mode too, with the overlay on, or at a particular venue.
    - **Opponent sinking (owner: "the player against me is sinking at any frame rate into the ground"): not
      reproduced.** `ts3play_host` / `ts3play_fsi` (`dec21_play.txt`, 20 snaps through a point and the between-point
      shots at Roland Garros, 60 FPS, host path vs FSI): the far (CPU) player's full body, feet and shadow are
      drawn on the court in every play snap; host and FSI snaps 009-020 match (mean diff 1.1-1.9, animation phase
      only). Needs the owner's details: venue, mode (exhibition / career / doubles), when (serve, rally, replay,
      close-up) and how deep, or a picture.
53. **2026-12-21 — Root-cause fixes for all 5 owner-reported issues (built, awaiting owner play verification — game not launched):**
    - **Progressive slowdown (60 -> mid-40s FPS) on RTX 4090 (`src/topspin3_power.cpp`, SDK `graphics_system.cpp`):**
      - `topspin3_141.log` showed `gpu fence = 0.00 ms` while `no commands` climbed `0.15 ms (1.1x) -> 18.97 ms (40.1x)`
        and FPS dropped `60.0 -> 42.2`. Each stall was `0.40-0.47 ms` (one Windows timer tick from `NtDelayExecution(-1000)`
        in `ts3_fence_wait_sleep_us = 100`). Because `wait_start` only reset on gaps `> 2 ms`, per-frame `BlockOnFence`
        checks `< 2 ms` apart never reset `wait_start` and slept on every poll. Fixed by defaulting `ts3_fence_wait_sleep_us`
        to `0` on `_WIN32` (`100` on Linux/Steam Deck) and tightening the new-wait gap threshold to `250 us`.
      - In 120 smoothed exclusive fullscreen on a 120 Hz VRR display (`topspin3_141.log`), `graphics_system.cpp` disabled
        `vblank_from_display` (`n > 1.0 && present_variable_refresh`), letting the free-running 60 Hz timer drift against the
        120 Hz FIFO swapchain (`gpu fence` 5.9 -> 11.2 ms, `swap` 4.3 -> 12.6 ms). Fixed by checking `n > outputs_per_frame`
        (`2.0` when `frame_interpolation` is on, `1.0` otherwise), so 120 smoothed locks 1:2 to a 120 Hz display.
    - **Players sinking under the ground in 60 & 120 FPS (SDK `vulkan/command_processor.cpp`):**
      - `gpu_skip_unchanged_fetch_constant_writes = true` skipped `InvalidateVertexBufferResidency` when fetch constant
        dwords matched their prior value. Because `vertex_buffers_in_sync_` is not cleared by write watches, `IssueDraw`
        skipped both `gpu_reupload_xps_window` and `shared_memory_->RequestRangeForDraw` for in-place dynamic vertex
        buffer updates. Fixed by always invalidating vertex buffer residency for written fetch constant ranges even when
        dwords are unchanged (still skipping `kConstantBufferFetch` and `texture_cache_` invalidations when unchanged).
    - **120 FPS broken animations & audience flicker (SDK `command_processor.cpp`):**
      - `ts3dec21draw.log` showed three defects in `InterpBuildTable` / `InterpSwap`: (1) `prev_draws` keyed only by
        `draw_key` and matched strictly by occurrence index, so frustum shifts cross-matched spectators across the stadium
        and mixed 336-write batches with 48-write single-spectator draws; (2) the `0.5 * max(|a|, |b|, 1.0)` jump check
        falsely rejected centimeter-scale player bone translations crossing zero (`0.28 -> -2.05`, `-0.037 -> -0.924`),
        splitting body parts between `t=0.5` and `t=1.0`; (3) `frame_interpolation_capture_exact = true` skipped the exact
        replay, leaving EDRAM/depth/resolved targets holding the `t=0.5` blended frame into frame N+1.
      - Fixed by keying `prev_draws` by `(draw_key, write_count, first_reg, last_reg)`, using a per-bucket cursor with
        nearest-neighbor search over unused candidates for repeated keys, restricting jump checks and blending to vertex
        shader float constants (`< 0x4400`), using a scale floor of `8.0` plus a unit-basis dot-product flip check
        (`dot < -0.25` for unit 3-vectors), and defaulting `frame_interpolation_capture_exact` to `false` (keeping
        `frame_interpolation_deferred_present = true`).
    - **PC SETTINGS focus jump to last category & back (`src/topspin3_menu.cpp`):**
      - Backing out of a PC Settings `ValueList` row runs `$SMainMenu.B6329/B6341/...`, which focuses `|Button8|Interaction`
        (`KEYBOARD AND MOUSE`) and runs `__Action_56` / `__Action_68` / `__Action_112` / `__Action_159` (`|ValueList|..|..|BottomBar|SceneName`),
        none of which were wrapped (only `__Action_110` for `|Interaction` was), leaving focus on `Button8` until the 900 ms
        `TS3PcLater` timer fired. Fixed by wrapping all five back-completion steps (`__Action_56`, `__Action_68`,
        `__Action_110`, `__Action_112`, `__Action_159`) to call `finishBack()` immediately at slide end, plus intercepting
        `|Button8|Interaction.Focus` (`TS3PcBounceFocus()`) whenever a non-last category is selected (restored on selecting
        the last category or exiting PC SETTINGS).
    - **Pause menu out-of-place rows & removed `LauncherDialog` overlay (`src/topspin3_menu.cpp`, `src/topspin3_menu.h`, `src/topspin3_app.h`):**
      - Defaulted `ts3_pc_pause_rows`, `ts3_pause_rows_borrow`, and `ts3_pause_rows_own` back to `false` (restoring the
        clean stock 4-row pause menu). Removed `OpenPcSettings()`, `LauncherDialog settings_`, `ts3_pc_settings_overlay`,
        and the `ts3:settings` overlay hook completely so the old ImGui `LauncherDialog` cannot open anywhere.
    - Built `win-amd64-relwithdebinfo` (`topspin3.exe` + `rexgpu-xenosrd.dll`) with zero errors; awaiting owner testing.
54. **2026-12-21 — Post-playtest follow-up (`topspin3_145.log`, `ts3perf_h4k.log`, `ts3dec21draw.log`):**
    - Verified working from entry 53 in `topspin3_145.log`: PC SETTINGS back-focus jump fixed (6-7 ms vs 918 ms),
      stock 4-row pause menu restored with `LauncherDialog` removed, 60 FPS progressive slowdown eliminated
      (`no commands` 18.97 -> 0.06 ms, locked 60.0 FPS for 74 s), 120 Hz vblank lock active in exclusive fullscreen.
    - **120 (smoothed) 44 FPS slowdown & heavy 4K GPU load (`command_processor.cpp`, `vulkan/texture_cache.cpp`,
      `config/topspin3.runtime.toml`):**
      - Restored `frame_interpolation_capture_exact = true`: turning it off forced 3 full 4K 2x-MSAA frames per
        guest frame (22.5 ms = 44.2-45.6 FPS on RTX 4090 in `topspin3_145.log`, slowing game speed to 73%).
      - `ts3perf_h4k.log` (4K `3x3` host path on RTX 4090) showed `TexUpCopy = 3.71-3.81 ms (16x)` in play
        (`5.61 ms` in close-ups = 45% of total 4K GPU work), `RtTransfer = 1.80 ms (18x)` (22%), and
        `topspin3_145.log` showed `submit = 31.6x/frame` (`OnPrimaryBufferEnd` breaking the 4K 2x-MSAA render
        pass 31 times/frame and flushing/reloading VRAM).
      - Enabled `vulkan_storage_image_texture_loads = true` (guarded by `texture_key.tiled && !pipeline_float_convert`,
        deferring scratch buffer acquisition when unused), `rt_skip_overwritten_transfers = true`,
        `vulkan_deferred_resolve_clears = true`, `vulkan_scaled_resolve_write_barrier_overlap_only = true`, and
        `vulkan_submit_on_primary_buffer_end = false` in `config/topspin3.runtime.toml` (+ synced `topspin3.toml`).
    - **120 (smoothed) crowd flickering / teleporting & split bones (`command_processor.cpp` `InterpBuildTable`):**
      - `ts3dec21draw.log` lines 455-470 showed the O(1) cursor fast path accepted shifted crowd spectators 1-3 m
        apart (`rel = 0.17-0.49 < 0.5`) instead of searching for their real `rel = 0.003` match, teleporting
        spectators between seats on `t=0.5` and snapping back on `t=1.0` at 120 Hz; and player bone deltas
        (`6.73 -> 1.44`) still tripped `jumped = true` under the `8.0` floor.
      - Fixed `InterpBuildTable`: multi-instance draws (`bucket.draws.size() > 1 && writes <= 64`) require a tight
        cursor match (`cur_rel < 0.02 && cur_abs < 8.0`) or full bucket scan (up to 512) with strict acceptance
        (`cand_rel < 0.12 && cand_abs < 20.0`), never cross-blending across seats; newly visible edge spectators
        keep their world position exact and borrow only exact-matching shared camera registers from the bucket's
        last matched draw; skeletal/unique draws use a `30.0` scale floor.
    - **Players going into the ground (open):** Confirmed still occurring in both 60 and 120 FPS after the
      `InvalidateVertexBufferResidency` fix. Audited Vulkan vertex residency, constant/push descriptors,
      resolution scaling / NDC, and PPC/VMX/FPU codegen (`floating_point.cpp`, `vector.cpp`, `memory.cpp`,
      `arithmetic.cpp`, `logical.cpp`, `system.cpp`) with no clear fault found in code; needs reproduction
      details (screenshot/clip, venue/player/mode, and whether it still happens at 1x 720p or `fsi`).
55. **2026-12-21 - 120 (smoothed) cinematics: in-between self-shadowing fixed (owner: at 120 fps the 60 FPS cinematics flicker and look out of place):**
    - **Symptom:** at 120 smoothed the 30 FPS intro close-ups present 60/s; every other present (the in-between replay)
      drew the player darker, with hair and headband shadows smeared across the forehead and face (bright red shirt
      pixels fell 35-90 % against the exact frame beside it). Seen in `ts3s_cap8d`, `ts3q_fix_a`, `ts3ac_dump`,
      `ts3ao_fix2_a/b` (present captures); `ts3x_exact120` (`frame_interpolation_exact=true`) clean.
    - **Frame layout** (shader dumps `shaderdump/`, `debug_log_draws_ps=...`): first a 512x512 shadow-map depth pass
      (VS `2EFD54`, PS `5B6E5E` alpha-test discard, `COLOR_MASK=0`, two 10-draw light groups); then per 640x360 EDRAM
      tile a full-screen background/lighting quad (VS `68F576`, PS `7686DF`, re-uploads all 2048 float constants = the
      shared lighting/shadow state) and the skinned characters and crowd (VS `EBE06B`, PS `15CD6D12`; 53 bone matrices
      + 33 float4 per character draw, crowd 21 bones). A bone matrix is a row-major 3x4 block of 12 dwords (`[R|t]`,
      t in the 4th column); the VS fetches 4 bones per vertex through indexed constants `c[0+a0]` (address register =
      bone index * 3, set by `maxas`), transforms by the camera view/projection and computes shadow coordinates from
      the view-space position with a precomputed shadow matrix.
    - **Cause:** the skinned VS mixes the camera view matrix (view-space position) with a precomputed shadow-lookup
      matrix (constants `c207..c223`, uploaded in the 2048-constant snapshot) while the shadow map is rendered with
      the light view-projection (`c177..c184`, in the shadow pass's 2048-constant upload). Blending any of those
      constants makes the in-between shadow lookup drift against the replayed shadow map (first-order error -> whole
      character in shadow / smeared hair shadows; `ts3ao_fix2` with the shadow constants cur but the camera blended:
      52-59 dips at 0.11). `blend_skip_ps` bisect: skipping all four families (`ts3ae`) clean, skipping one family at
      a time still showed dips (5B6E5E white -> `ts3aj`, 15CD6D12 -> `ts3ai`, 7686DF -> `ts3af`, 2E372EA2 -> `ts3ak`);
      constant dumps (`frame_interpolation_debug_dump_ps/from/to/min_w/min_reg`, `ts3al`, `ts3an`) showed the changing
      light/shadow constants in the 2048-dword uploads of the shadow pass (`5B6E5E w2048`, `r2D0/r2D2` light view
      translation, `r2E0..r2E2` projection) and of the background quad (`7686DF w2048`, `r320..r323`, `r34C..r35E`).
    - **Fix** (SDK `command_processor.cpp` `InterpBuildTable` + `InterpFrame::draw_flags`): matched draws whose write
      list starts with a run of >= 4 rigid 3x4 rotation blocks (skinned meshes), depth-only draws (RB_MODECONTROL not
      colour-depth, or colour mask 0) and whole-constant-file uploads (>= 2048 float constant dwords) now blend
      **only** their leading bone matrices (rotations slerped by `InterpBlendRotation3x3`, 4th column linear); every
      other constant of those draws stays the current frame's value, so the shadow map, the shadow lookup and the
      lighting all agree on the in-between pose. Non-skinned draws keep the normal blend (camera pans stay
      interpolated at 60 Hz: `ts3ar_verify_a` close-up shifts are uniform every present). Earlier items kept: slerp of
      bone rotations, crowd multi-instance strict matching (multi-instance <= 96 writes with >= 4 draws), `InterpReplay`
      consumed-table warning. Debug switches added (GPU/Debug, off/empty by default): `frame_interpolation_debug_match`,
      `frame_interpolation_blend_scope`, `frame_interpolation_debug_dump_ps/from/to/min_w/min_reg`,
      `frame_interpolation_blend_skip_ps`, `frame_interpolation_bone_only_ps`.
    - **Verified:** `ts3am_fix_a` (depth-only rule only): 24 alternating dark in-betweens (ratio 0.63-0.85);
      `ts3ao_fix2_a/b` (shadow constants cur, camera still blended): 52-59 dips (0.11); with the final rule
      `ts3ap_bone15` and `ts3ar_verify_a` (`dec22_cine_cap10`, 626 captures each: intro cinematics incl. panning
      close-ups, walking shots, crowd shots): **0** in-between dark frames; `ts3as_rally3x` (`dec22_rally120`, 3x,
      1,200 gameplay captures over the rally keys): 60.0 fps outside capture bursts, sampled bursts clean, players and
      shadows on the court.
    - **Owner sinking report** ("players going into the ground when they hit the ball"): still not reproduced
      (`ts3as_rally3x` 3x 120 smoothed rally hits, earlier 1x/60/120 runs). The in-between bone blend is now slerped
      and only touches bone matrices (plain linear blending shrank fast-rotating skeletons on in-between frames, a
      plausible cause at hits); please retest and send venue/mode/screenshot if it remains.

56. **2026-12-21 (evening) — How the match steps, what "real" frames above 60 would take, the pause menu's calls,
    sinking players (code and data only: NOT RUN YET, nothing here was seen in the game).** Tools:
    `tools/schedule.py` / `modules.py` (the game's module schedule from SystemData.bin), `sceneflow.py` (a scene's
    actions), `fdis.py`, `crcnames.py`, `xbintree.py`, `arcfile.py`; `lua50.py` now reads the game's own UTF-16 constant type (9).
    - **Corrects NOTES 12, 18 and 23.** The main loop (`82A29368` -> `828DFE68`) measures no time. The catch-up loop
      `sub_827B46E0` belongs to a class no data uses. The step count comes from the schedule, by game mode:
      - `ThreadingCommon60` (rallies, pause, free camera, 60 FPS replays): **one step a picture**.
      - `ThreadingCommon30` (cut scenes, 30 FPS replays): **two steps a picture**.

      So "more than one step when a frame runs long" (NOTES 23) is wrong. A rally slows in proportion below 60 (40 FPS =
      2/3 speed); cut scenes hold down to 30 pictures a second. NOTES 12's unchanged set length at 35-50 FPS is no proof
      against this: much of a set is not rally. `sub_8221FF58` (NOTES 18) is the crowd's animation on the drawing side,
      1/60 s a picture: that is why its constant did nothing to the match speed.
    - **Where the step enters:** pads (`CPaddleManager` 8299C480, `CInputMapper` 82945FE0); gameplay and AI (step counter
      GameplayState+0x220, raised in 827EF098, 150 reads in 69 functions, some for an exact value: 827B4EC0 tests
      `== 2`); the ball (827B9978 reads a table with one point per step, 15 call sites); seconds turned into steps with
      x60 (827C4900, 827E1BE8, 827EC700); animation inputs in whole frames (FramesSinceHit, WantedNbFrame, ...); camera
      (82961760, computed in the step); replay recording (829B4128); UI animation. No separate match clock was found.
    - **(a) A 1/120 or variable step: not realistic.** Every item above, plus frame counts in Settings.bin and the
      animation data, would have to change together, with no way to prove the AI and ball still behave as on the console.
      Not written.
    - **(b) Steps stay at 60, more pictures between them: possible, but not new motion.** The camera follows the step
      too, so there is nothing "real" to show between two steps. In-between motion can only be computed from two steps.
      The engine keeps what that needs (FrameSynchro Frame[1..3], and `CAnimMatrixSync` 829C4B00, which already blends
      two poses at 0.5), so it could be drawn by the game itself instead of by matching GPU draws. Still in-between
      frames; not written.
    - **Written, off by default: `ts3_step_clock`** (`src/topspin3_pacing.cpp`). `slow`: a late rally picture gets a second
      step the way a cut scene does, meant to hold the speed down to 30 pictures a second. `both`: also draws without a
      step when the display is faster than 60: right speed at any rate, but those pictures repeat the same moment.
      Known gaps: online play (both machines count steps, leave it off), crowd animation still follows the picture rate.
      **Not run yet.** Tests, each with `ts3_step_clock_log = true`:
      1. `off`: 60 / 30 pictures as before, `set_timing.txt` as `speed60`.
      2. `slow` with a heavy load at 40-50 FPS in a rally: ~60 steps/s in the log, no hang, one shot per press, cloth
         and ball right; the same rally timing as at 60.
      3. `both` at 120 Hz and with `vsync = false`: ~60 steps/s, set end as `speed60` (~175 s), pictures without a step
         stable (no flicker, HUD there), cut scenes at their usual speed.
    - **Pause menu, scene `SInGame`** (every row's calls read from its actions and Lua). Opened by `SIGMatch`: START, or
      the match state going to Pause. All rows are always there; only their contents change.
      | Row | Calls |
      |---|---|
      | RESUME MATCH (A), START on any row | `EXPORT_ApplyParams`: next state InGame, or FreeCam; keeps the camera choice; `PopScene` |
      | B on any row | offline: next state = the state before the pause; `EXPORT_RestoreOldCamera`; `PopScene` |
      | CAMERA (left / right) | sets the camera type, `ChooseInGameCamera` 8277B348. Fewer choices or others online and in doubles; "free cam" (`ChooseFreeCamera` 8276FE88) only in debug mode |
      | CAMERA FOLLOW | sets the bool, `ChooseInGameCamera` |
      | EXIT MATCH (A) | the YES / NO box (id AAFD80D9; text by season / tournament / online / other). YES: online `DisconnectReferee_DeclareForfeit(v)` 82764780, then `Forfeit(pad)` 82773E08 and next state InGame. `Forfeit` only sets a flag and the side in the rules' inputs: the match ends itself |

      Online the match does not stop: opening and B skip the state changes, and EXIT MATCH has another text.
    - **Top Spin School has its own pause scene, `SInGameSchool`** (opened by `SIGSchool`): resume, camera, and two exits
      behind the same YES / NO box: back to the exercise's brief (box id 83327A3D, `ChangeScene('SIGSchoolExerciseBrief')`)
      and the lesson list (B7BA0228, `ChangeScene('STopSpinSchoolLessonSelect')`). It never calls `Forfeit`. A custom menu
      needs a second set of rows for it.
    - **For a custom menu:** keep the stock scene open (it holds the pause, the pads and the YES / NO box), hide what it
      draws, and call the same scene actions, not the C functions one by one. To hide in `SInGame`: the panel meshes
      (`MapInGame*`), the header (`HeaderAnime`), the four rows (nodes 21, 23, 25, 28) and the footer line. NOTES 22 hid
      the panel group in the layout; hiding the rest is **not run yet** (test: open and close pause with all of it hidden,
      the match picture behind untouched, YES / NO box still drawn).
    - **Sinking players: no cause found in the code.**
      - No foot IK or ground-height step was found in the game's own code. Havok's foot IK is there only as type names,
        and nothing in the code refers to the skeleton's `B_LeftFoot_IK` / `B_RightFoot_IK` names. `CPlayersCollisions` only
        sets flags. So how high a player stands seems to come from the animation alone.
      - 120 (smoothed) blends each bone between two real poses, so a right pair of poses can't give a height below both;
        only a wrong pair could. It also can't explain sinking "at any frame rate".
      - Left over: stale vertex or bone data in the drawing (NOTES 53's change was aimed at that; the owner's retest is
        open), or the pose itself. **`ts3_feet_log`** (new, off) tells them apart: every 2 s, each player's root and lowest
        bone heights from the game's pose. **Not run yet.** Test: play until a player sinks, note the time. Heights drop
        too = the pose (match side); heights as usual = the drawing. The first run must also show which of the three matrix sets is the
        bones in the world (lowest bone near the court's height).

57. **2026-12-21 (evening) — "120 (smoothed)" removed, cursor in the menus' style (built; NOT RUN YET).**
    - Owner: real frames only. The "Frame rate" row is gone from PC SETTINGS and the RecompLauncher settings, and
      `frame_interpolation` is set to false at every start, whatever an older settings file or the command line says
      (log line "Frame interpolation is no longer offered: off"). The row comes back when there is a true choice.
    - Cursor: SDK cherry-pick of `menu-cursor` a9788050 (33d6ae6d), style `src/topspin3_cursor.h` (white, red rim and
      glow, from code). Shown only while a list, a picker or a message box is up and the mouse was used last; hidden in
      play, with a pad and after a menu key. New rows under KEYBOARD AND MOUSE: Game cursor, Cursor size.
    - Test: `mouse_menus.txt` with `--frame_interpolation=true` (boots, the log line, focus and clicks as in `mouse4`). By
      hand, as pictures don't show a hardware cursor: its look, size and pressed state, gone in a rally.

58. **2026-12-21 (evening) — The port's pause menu in place of the game's (`ts3_pause_menu`, on; runs: see the end).**
    - Component: SDK `pause-menu` commits on `topspin3` (NOTES 57's cursor under them), style `src/topspin3_pause_style.h`,
      game side `src/topspin3_pause.cpp`. The stock scenes (`SInGame`, `SInGameSchool`) still open, so the game pauses, plays its
      sound and resumes by its own rules; only their drawing is skipped.
    - Hiding: `sub_822DFD90` is a scene's draw (vtable 820D3968 +0x40); scene + 0x22 = shown (setter `sub_822E04A0`). The hook
      draws the two pause scenes as not shown, from the first picture on.
    - Running a scene's own steps from outside: `sub_822DCC40(-, scene, &text)` is the setter of the scene property
      "sceneAction" (registered in `sub_822DCDA8`): it runs an action such as `$SInGame.If4651` in the scene.
    - Rows and what they run: Resume = `True4652` (next state = the state before the pause, wait for the texture packs, pop the
      scene: what B does, without `EXPORT_RestoreOldCamera`); Camera = the stock list's choice and `__Action_67`; Camera follow =
      `__Action_75`; Exit match = 3570564A := currentControllerNum, then `If4651` (YES of the stock question). School: Resume
      `Start4859`, Camera `__Action_0`, Restart lesson `Case4815`, Exit lesson `Case4826`. The lists' current values come from
      the attributes FD79D30A and 92769401, not from the lists.
    - Difference from the console: B there drops a camera change, A keeps it. Here every way back keeps it (it already shows).
    - `sub_822CA3E0` is the UI's update, once a frame: the picked actions run before it.
    - If the scene isn't as expected (30 frames) or stays up 4 s without the port's menu, the stock menu is drawn: a player is
      never left in a pause without one. Log lines "ts3 pause: ...".
    - The stock pause keeps the scoreboard and the name tags (P1's sits behind the stock panel, its edge shows in
      `ts3dec21pause2/006`). In a 16:9 picture the port's red bottom bar covered half of the scoreboard (`p4k_b`), so it is
      hidden while the menu is up (`ts3_pause_hide_hud`, on): works (`dkeys_c`, 4K `p4k_c`). The name tags P1 / CPU1 stay, as
      on the console: their scene SIGPlayerID is drawn into a picture that hangs in the court (scene + 0xA0 = 1, like the
      court's own displays), and the last picture stays there whether the scene isn't drawn (`dkeys_c`) or is drawn empty
      (`dtag_a`). `ts3_pause_log_scenes` lists the scenes drawn during a pause.
      At 21:9 the scoreboard no longer moves to the middle during the pause (the pause scene isn't counted as shown).
    - The game's texts: `Core.arc` 7E885948 (en), 803E07B4 (es), B7977968 (fr), E26082C0 (de), 297FBE13 (it): entries of
      {id, offset from the id to its slot, type}, the slot holds an offset to UTF-16 text. The menu's rows are the port's own words
      in the same five languages; the PC Settings page is English, as in the main menu.
    - Tests: `tests/input/pause_menu.txt`, `pause_keys`, `pause_window`, `pause_school`, `pause_size`, `pause_cost`. Keys,
      mouse, resize and the close button: `tools/post_input.ps1` on the PC (posted keys only arrive while the game has the
      input focus), `tools/deck/post_input.sh` on the Deck, there inside a headless gamescope (`tools/deck/run_nested.sh`): on
      the Deck's own displays the focus stays with Steam and the game gets no key. `hid_virtual_pad` "unplugged" takes the
      test pad away during a run. On the Deck its own controller must be ignored (`SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT`),
      else the test pad is player 2 and the game stops at the sign-in question (`dkeys_a`).
    - **Runs.** PC, 1280x800 window (`pmenu1`, `pmenu2_t2`): no picture of the stock menu at opening or closing; START opens and
      closes once; A on Resume doesn't serve; camera and follow change and read back right; No and B on the questions; Exit
      match gives the match up. PC, 3840x2160 (`p4k_b`): sharp and right but for the scoreboard above. PC (`pwin_b_t2`): the pad
      unplugged with the menu open, back as a DualSense: the menu stays, the prompts change. The window's close button ends the
      game at once, as in play (`quit_dialog` is off here). Deck, native, 1280x800 (`dkeys_c`): Escape opens and closes, tabs
      by E, a picked key and the volume saved by Apply (settings file read), mouse: click changes a row, right click goes
      back, click on Resume.
    - Fixed on the way: the Camera rows took the next entry (1-based places in a list counted from 0); Defaults in the
      shared menu now goes back to the port's shipped settings file (`PauseMenuExtras::defaults_path`).
    - Deck `dkeys_d` (23:00, no overlap; copies of the settings file after each step): Apply (volume 100 -> 90), Discard (80 is gone),
      Move up = T, Resolution changed and put back by Defaults, Defaults + Apply: volume 100 and Move up = Up again.
      SDK `pause-menu` 2ea1879f pushed after it.
    - Deck `dwin_a` (23:32, no overlap): the pad unplugged with the menu open, then keys, then back as a DualSense, prompts right each
      time; window 1000x800 and 1720x720, full screen on and off with the menu open; unplugged and back in play; Quit to
      desktop with Yes ends the game. RB+START (the SDK's quit question, `quit_dialog`) does nothing while the menu is up.
      PC: unplugging (`pwin_c`) and the two sizes, then the game froze at `set fullscreen` (`pwin_d`): the script holds the input lock
      while Windows waits for the window's thread, which waits for that lock to read the pad for the menu. Fixed in the SDK (the
      setting is applied in the UI thread, b8390242); `pwin_e` (00:45): all of it right on the PC too, Quit with Yes included.
    - PC Settings > Screen mode, windowed to borderless and back with Apply, on Windows with the menu open: right (`pmode_a`, 01:27).
    - School, Deck `dschool_a` (01:08): the menu's lesson rows show, Exit lesson with Yes goes to the lesson list. Vibration was off.
      `dschool_b` (02:02): Camera to TV close and Resume, Restart lesson with No (menu stays) and Yes (back at the lesson's introduction).
    - German, Deck `dde_a` (02:15): rows, values, notes, question and bar in German; the PC Settings page stays English.
    - Cost, Deck, native, 1280x720, `pause_cost`, two runs a side, no overlap (`dcost_on1/2`, `dcost_off1/2`), 25 s paused: 60.0 FPS and 16.67 ms in
      all four, worst frame 17.7 ms; APU power 7.09 / 7.13 W with this menu, 7.20 / 7.04 W with the console's (play: 7.0-7.5 W). No difference.
      **All nine checks are done.**
    - Known: PC Settings is English in every language; the menu makes no sounds of its own.

59. **2026-12-21 (evening) — One game at a time on the Deck.** Two games at once hung its graphics driver today (Mario
    Odyssey and one of ours). `tools/deck/remote_run.sh` now asks by program name before every run what runs there (the
    other ports, compilers, topspin3 too) and waits up to 30 minutes, else ends with 75; during the run it prints
    `OVERLAP` lines. If the Deck can't be asked, there is no run. It no longer kills a running topspin3 (it could be the
    owner's). `CHECK_ONLY=1` only asks. `bench.sh` and `bench_ab.sh` leave out runs that were refused or overlapped.
    `monitor.sh` gives power as the mean of a reading every 0.5 s with two decimals (was one reading per interval, in whole
    watts): copy it to the Deck before the next measurement. Checked: made-up program lists, and once on the Deck (Forza 3
    was running: it waited), then `dkeys_a` (Mario Odyssey started during it: 9 `OVERLAP` lines) to `dkeys_c`.
    - `tools/wsl_build.sh`: the Linux build and package under the shared `build.lock`, frozen while a timing run is on.

60. **2026-12-21 23:55 — No test on the Deck vibrates (owner).** `run_native.sh` (and so `run_nested.sh`), `run.sh` with a script and
    `launcher_test_linux.sh` add `--hid_rumble_enabled=false` as the last argument; the game's default stays on. Applying PC Settings
    in a run writes every setting, so the test's own settings file says false, and Defaults turns vibration on again for the rest of
    that run (`pause_keys`). So a run with a test pad also leaves the Deck's own controller out, in the script itself. Measured
    runs without a test pad need only the flag. `--hid_log_rumble=true` shows in every log what the game asked for.

61. **2026-12-22 00:55 — The guest vblank flips between display and timer in a window on this PC's screen.** "Guest vblank" lines
    per log: 57 (`pwin_e`), 41 (`pwin_c`), 9 (`pwin_b_t2`), 1 in the others of the last 90 runs. In `pwin_e` the 2 s stretches with a flip
    show 58.97 FPS on average (18 of them), those without 59.96 (27), 30 FPS camera cuts left out. Cause as in GRAW 2's NOTES 52:
    `vblank_from_display` on a display with a variable refresh rate. GRAW 2's fix has not run yet; take it once it has.

62. **2026-12-22 — `ts3_step_clock=slow` at 45 FPS: the rally is right, the end of a point is late. Stays off.** PC, build `step1`,
    `step_rally.txt` (the first game, one serve press a point, nothing else), `--ts3_step_clock_log=true`; 45 by
    `--video_mode_refresh_rate=45`. The same script gives the same points: point 1 took 6.372 and 6.374 s in two runs at 60.
    | From the serve press to the cut after the point | 1 | 2 | 3 | 4 |
    |---|---|---|---|---|
    | 60, stock (`rally2_off60`) | 6.37 s | 6.01 s | 6.40 s | 6.67 s |
    | 45, `slow` (`rally_slow45`) | 6.73 s | 6.47 s | 6.82 s | none in the 14 s that were left |
    | 45, stock (`rally_off45`) | 8.81 s | - | - | - |
    - `slow` runs 60 steps/s at 45 pictures/s in the rally (30 extra in 2 s). At the same moment after the press (six snaps to 2.9 s) the ball is
      mostly within 5 pixels of the run at 60 (17 at most, in its fast flight), the players' poses and places are the same.
    - The cut comes 0.36 / 0.46 / 0.42 s later than at 60. `ts3_match_state_log` (new, off; `s2_off60`): the match marks the point as over
      (match state + 0x30) and the game mode goes InGame -> CutScene 63, 64, 65 and 82 pictures after that. Counted per picture that is 0.35-0.46 s
      more at 45. What counts them: NOTES 64.
    - `s2_slow45` (03:53, same script and log): over to cut in match steps 84 / 85 / 84 / 110, which at 45 are 63, 64, 63 and 82 pictures: the same
      counts as at 60. So it is counted in pictures, by something outside the match's step list. That is the shot sequencer (NOTES 64).
    - **Open:** after point 4 the players were still walking off in the rally camera 14 s later in `rally_slow45`. Not in `s2_slow45`: there the
      cut came. So it happens sometimes, 1 of 2 runs. Cause: NOTES 64.
    - `match_quick.txt` reaches the first serve 36 s after the script's start (`step_rally.txt`: about 65 s), with the same first point in the pictures.
    - Cut scenes at 45 are still slow (22.5 pictures/s, 45 steps/s) in both: they already take two steps a picture.
    - Sinking players: none in the 54 pictures of the near player's serve in these runs (45 and 60). No rally shots were in them.

63. **2026-12-22 — Sinking players: feet do go below the court in some strokes, by a few cm (open).** PC, 60 FPS, stock steps, build `feet1`,
    `rally_shots.txt` (`shots_a`): the short way in, then the shot button held and let go 60 times, 180 pictures.
    - One pose written out (`ts3_feet_dump`) shows what the data is: `CAnimMatrixSync` + 0x14 holds the joints in the player's own space, y up, in cm,
      the court at 0; + 0x20 is each joint's place relative to its parent (the first = the hips); + 0x34 the player's place on the court, height 0 all the time.
      The set NOTES 56's log called the first (+ 0x10) is for the skin, its numbers aren't heights.
    - A joint was below the court in 3 of the 70 two-second windows: -0.56, -1.09 and -3.33 cm, the last while the near player returned a ball low (hips 60 cm). `s2_off60`
      (serves only): never. `s2_slow45`: -6.39 once, the player on the far side. The shoe's sole is lower than its joint, so it goes deeper still.
    - The close pictures of the near player show nothing wrong; they were taken at fixed times, not at those moments.
    - Not known: whether the console does the same (the strokes' own data) or a step after them (feet put on the ground) goes wrong here.
    - The foot targets are a dead end (read 2026-12-22, 05:00). The names `B_LeftFoot_IK` / `B_RightFoot_IK` are used in one place only, 82746848, which pairs
      left and right joints; 82746A70 then swaps each pair to mirror a pose. No joint of that name is in the game's files (all archives searched except the courts;
      `B_LeftFoot` and `B_LeftToeBase` are there). Havok's own foot solver (`hkbFootIkModifier`) is named in the program only in type descriptions, and those files
      hold plain animations (`hkaSplineSkeletalAnimation`), no behaviour that would start it.
    - So no step that puts the feet on the ground was found: their height comes from the strokes and how they are blended. NOTES 65 shows it in the strokes' own data.
    - Deck, `rally_watch.txt`, 4 minutes each, build from before the fix: stock at 60 (`dw60_off1`) dips in 8 of 248 windows, -0.38 to -3.73 cm; `slow` at 45 (`dw45_slow1`)
      in 9 of 250, -0.42 to -4.77 cm. So the second step is not the cause.
    - `dw60_off1` also had a joint 4 m below the court (-397 and -400 cm, player E858A840) in two windows, 04:59:47 to 04:59:51, during the change of ends (scoreboard and
      the player's close shot, k093 to k095). Not a rally, and the pictures show nothing wrong: both sit on their benches without a racket, so it is probably the put away racket (not checked).
    - Written, not committed yet: `ts3_feet_log` names the joint and the length of each such moment, `ts3_feet_snap=<cm>` takes four pictures of it.
      **Not run yet:** `rally_long.txt` (`long_a`, about 5 minutes of play).

64. **2026-12-22 — Why `ts3_step_clock=slow` cuts late after a point, and sometimes never (found by reading; the fix is written, not built or run).**
    The camera shots come from a sequencer that runs once a picture, outside the match's step list (`CInGameSequencerBegin` 82857978 -> 828556B0,
    then the shot scripts in 82859690 -> 82859528 -> 828594C0 -> 82858E30). In a picture with two steps it still runs once. Two things depend on that:
    - **Late:** (corrected 2026-12-23, NOTES 66: after a point it is another command, kind 0987BD5B.) A shot script's "wait N" (kind 803CD57F, at 828592C0) adds 1 each time it runs and ends at N. After a point the script gets to its fourth
      command, stays there for about 60 pictures, then the game mode changes to CutScene (`ts3_sequencer_log`, run `q60_a` at 60; that run was stopped by a quiet
      lock after the four points, so it is a lead and no result). At 45 the same count takes 0.35 s longer.
    - **Never:** the match says "the point is over" with a flag (sequencer + 0x10C -> + 0x85, raised at 827EEFE4) that is up for one step: in all four points of
      `q60_a` it was down again in the next picture. The sequencer looks once a picture (82857658). If the first of two steps raises it, the second takes it
      down before anyone looked, and the cut never comes. At 45 that is one step in four. The flag + 0x62 (start of a rally) is up for one step too.
    - The fix, only with `slow` or `both`: in a picture with two steps a running wait counts two, and a flag that was up after either step is shown to
      the sequencer once. With the clock `off` nothing changes.
    - Deck, build from before the fix, `rally_watch.txt` (4 minutes of play): with `slow` at 45 (`dw45_slow1`) a cut never came after about 15 points and the match stood
      still in the rally camera for the last 2 minutes; stock at 60 (`dw60_off1`) got every cut. So a missing cut hangs the match. `dw45_slow2`, the same
      again, hung after the very first point. With the PC's runs that is 3 in about 24 points, fewer than the one in four expected, so this may not be the whole cause.
    - Built 2026-12-22 04:54 (Windows, build 72). **Not run yet:** `dw45_off1` on the Deck (stock at 45, before the fix; stopped for the pause of 2026-12-22, no result), `fix45_a` on the PC (`step_points.txt`, with it),
      then at least three runs a side before it may go on by default.

65. **2026-12-23 — Read only, nothing built or run: feet go below the court in the game's own strokes; F9 and F10 of the playbook for this game.**
    - **Sinking players (NOTES 63).** The 4,798 strokes and moves of a match are one 30 MB Havok 5.5 file inside `Core.arc`, for two skeletons (thigh 42.7 / shin 44.4 cm and 45.6 / 42.3 cm).
      The 2,792 spline-compressed ones were decoded and the ankle and toe joints' heights worked out for every third frame. Check of the decoder: every stream ends exactly at the next
      object, mirrored pairs come out mirrored, and the lowest foot joint of a stroke is about 1.2 cm up (middle half 0.87 to 1.43).
      - 84 of the 2,792 go more than 0.5 cm below the court, 38 more than 1 cm, 9 more than 2 cm, the deepest -3.81 cm; always a toe joint. Nearly all belong to the first skeleton.
      - The running game showed -0.4 to -4.8 cm, and -6.4 once (NOTES 63). So dips of this size are in the disc's data, and the console, which plays the same data, must have them too.
      - Not shown: that this is what the owner saw; the 2,006 delta-compressed ones; what blending two strokes adds; whether the drawing adds something of its own.
      - A fix would be ours, not the console's: lift the player by the depth of the lowest foot while it is below the court, with a switch. Not written.
      - Tried and wrong: `HeightToScaleConfig` of the motion planner looked like a stroke scaled to the ball's height. The place that reads that pointer (827C2BA8, 827D57F0) turns a direction.
    - **F10, waiting for a helper without a limit.** The game holds Havok's job queue (82979688 `TtGetNextJob`) and its multi-threaded step (8288E228), and both wait without a limit.
      Read: the queue itself has no gap (a helper counts itself as waiting while it holds the lock, the wake-up is a counting semaphore). The step does have one: the first thread frees as many
      helpers as it has counted, and one that comes later waits for ever. But only one place in the program steps the physics (82976F30 -> 8289B010), so no helper is ever there: it can't
      happen here unless two threads update the same physics world. The game's own worker (`ModuleManager_%i`, 828D3440 / 828D3590) signals with events; no gap seen.
      Not read: the other 40 or so waits without a limit (D3D, sound, files). No rare freeze is known in this game, so no search was started.
      From the SDK session the same day: our SDK branch can freeze at one place of its own, two threads that allocate and free physical memory at once with
      `invalidate_gpu_caches_on_alloc` on. GRAW had it in 3 of about 40 runs (its fix: f7d439f5). Not seen here; the fix comes with the shared SDK.
    - **F9, a prepared shader cache the driver can't read any more.** Our port keeps the driver's cache in a file the way the playbook describes, and no SDK copy gives the driver a cache folder of
      its own, so the fault is possible. The old logs, 342 warm starts on the RTX 4090 from 18 to 22 December, with the other ports running in between: the 802 or 1,084 pipelines took 57 ms in the
      middle, 91 ms at the 90 % mark. Nine were slow (1.3 to 13.8 s): five at another render scale (new pipelines, as it should be), one of 1.3 s without the file growing, and three at the first
      start after a longer break (`ar169`, `ts3pc1`, `ts3pc_h0`), where the file grew by a whole set. New shaders after an SDK change explain those three, but so would a rejected file: not settled.
      What is missing is a count of pipelines the driver really compiled (VK_EXT_pipeline_creation_feedback): a request to the SDK session.
    - **The SDK takes back processor pinning.** `EnableAffinityConfiguration` (threading_win.cpp) gives the process all processors at its start, whatever it was started with. Requested: leave it alone if
      the mask it was started with is smaller.
    - **Deck power, from the files of `dw60_off1`** (2026-12-22, native, 1280x720, Roland Garros by day, stock at 60, 4 minutes of play): 7.05 W on average, 7.71 W at most, processor 2,370 MHz; 86 of 117
      windows of 2 s at 60 FPS, the others hold the game's own 30 FPS close shots and cuts. The four `pause_cost` runs say 7.0 to 7.5 W in play. That is far below the 10.7 to 11.8 W of
      2026-12-20 (NOTES 49) and nobody knows why yet: another scene, or something on the Deck. One place only, and not through Steam: the goal is not proven.

66. **2026-12-23 — `ts3_step_clock=slow`: the match keeps its speed down to 30 FPS and every point gets its cut (PC, builds 74 to 77; off by default until the repeats).**
    - **What the runs showed that reading had not.** With NOTES 64's first fix the lost flag was put right at once (at 30: shown again and read), but the cut still came after 126 steps at 30 and
      84 at 45 instead of 63. A log of the shot script's commands: after a point it does not sit in "wait N" but in kind **0987BD5B** (82844860): "until the ball is dead (object at sequencer
      + 0x10C, + 0x84) and N pictures have passed". Its counter is in the same place (command + 0x10 -> + 0xC), so the same hook now counts both. No other kind waits in a rally.
      It also explains single cuts after 257 to 304 steps, in stock too: the ball was not dead before.
    - **Two faults of the clock found by a review before any run:** the first rally picture after a cut scene could get an extra step at a steady 60 (a long picture, and one with the other number of
      steps), and a pause could leave a debt for the next rally. Now the first three pictures after a change don't count, a debt outside a rally is dropped, and what is left over fades while
      each picture takes its own time. `work/clocksim.py` (the same arithmetic): no extra step at 60, 59.94 and 59.8, and 59.8 to 60.0 steps/s from 55 down to 30, also at jumping rates.
    - **Time of the cut**, `step_points`, steps from the point to the cut; stock at 60 has 63, 64, 65, 82:

      | Run | Pictures/s | Before (build 74) | Now (build 77) |
      |---|---|---|---|
      | `time30_a` / `time30_b` | 30 | 126, 129, 126, 168 | 277 (ball), 68, 72, 86 |
      | `time45_a` / `time45_b` | 45 | 84, 257 (ball), 88, 109 | 69, 67, 275 (ball), 83 |

      The few steps left over: the script's four short commands before the wait take a picture each. Rallies ran at 59.3 to 60.0 steps/s; one at 58.3 had pictures of 54 and 78 ms on a busy PC (at
      most one step is carried over).
    - **No more hangs:** `rally_watch` (presses all the time), build 77: 24 points at 30 (`play30_a`) and 23 at 45 (`play45_a`), none hung; the flag that a first step had raised was shown again and read
      21 and 8 times. Before the fix 3 of about 24 points hung. Judged by `work/cutcheck.py`, a rule that was tried on stock logs first.
    - **At 60 it changes nothing** (quiet block, PC 8 to 11 % busy): `slow60_a/b/c` 73 points, none hung, no flag shown again; in 238 windows of 2 s with their full 60 pictures/s one extra step (a 27 ms
      picture); `stock60_a` beside them 24 points. The first rule asked for rallies without a late picture, but every rally begins with two long ones, stock's too: the rule was changed after the
      runs, the counts are the same.
    - **Repeats, shared PC:** `time30_c/d`, `time45_c/d`: cuts after 64 to 72 steps, the fourth 85 to 89. `play30_b_t2`, `play45_b`, `play30_c`: 71 points, none hung. (`play30_b` gave way, no result.)
      Five of their 55 rallies ran at 58.5 to 59 steps/s, with 29.4 to 29.8 pictures/s on the busy PC.
      `play45_c`: 25 points, none hung, but **FAIL on match speed**: one rally at 58.7 steps/s with a picture of 106 ms, in the seconds a build of ours ran beside it. Repeated as `play45_d` (not run yet);
      `slow` stays off by default until that has passed.

67. **2026-12-23 — The mouse was stuck on the main menu's last three rows (fixed); a player seen sinking a metre deep (open).**
    - **Mouse, main menu.** OPTIONS, PC SETTINGS and EXIT GAME hang in a group of their own in the menu's tree, so with the focus on one of them the mouse saw a list of 3 rows and couldn't go back up to
      the other seven (already so in `pm4`, 2026-12-18, but not noticed). Now lines one step further up the tree belong to the list if they go on with the same left edge and distance.
      Two things to know: the focused row's text is moved aside by its A button and up by about 1 unit, so both are taken from other rows. `mouse_menus.txt` had the places of the old menu
      with 8 rows; brought up to date, with the way back up as a check. Run `mouse_f` (build 79): all 12 steps right. The cursor's own look isn't in such pictures (it is drawn after them).
    - **Sinking player.** `long_a` (build 77, 60 FPS, clock off, 3 minutes of play): while the far player (E858A840) hit a low ball, the pose itself went down for 26 steps: hips from +65 to -67 cm, a leg
      joint at -98 cm, then back (17:42:31). That is not the strokes' own few centimetres (NOTES 65); it fits what the owner saw. Once in about 15 minutes of play watched so far. The pictures were taken
      at the first 3 cm and don't show it.
      Next (build 79): `--ts3_feet_log=true --ts3_feet_snap=15` writes the last steps of both poses, before and after the corrections in 82746A70, when hips or legs were deeper than 15 cm.
    - The -4 m of NOTES 63 is joint 31 again, between games: not a leg, now left out of the search.

68. **2026-12-23 — Why players sank into the court while hitting: found and fixed. A fault of the port, not of the console.**
    - **Caught** in `sink_a` (build 79, 60 FPS, clock off): three times in five minutes, with pictures. The player drops into the court up to the shorts and the body folds up (head into the shirt).
      The pose trace: the hips go down 85 to 128 cm in 9 steps up to the hit and come back in 18.
    - **Cause** (read by four readers separately, then two tried to refute it; calculated from the disc's data):
      1. Around a hit the motion planner adds up to four correction poses ("Sbik", 2,006 delta-compressed additive clips in `Core.arc`) to the stroke, over 10 frames in and 20 out.
      2. Their floats are stored little-endian. At load 8285AC38 turns them round, and moves each through a floating-point register first (lfs, stfs).
      3. A stored rotation has w = 2.0 as a mark for "work w out yourself" (82859C4C). Before it is turned round, 2.0 is 0x00000040, a denormal number. The PowerPC keeps it. Our SDK runs scalar float code
         with denormals flushed to 0 (`include/rex/ppc/context.h`, FlushMask, SDK commit 3a33126e), so the mark becomes 0 and w stays 0. The compiler turned one of four moves into a plain copy, so one in
         four survives: 40,243 of 54,162 marks are lost, the hips' in all 2,006 clips.
      4. With w = 0 the blend 8285FEF8 gives height x (1 - 2 x weight) instead of the height plus a small correction. Calculated for the first case: -43.3 cm; logged: -42.8.
    - **Fix:** `src/topspin3_swing.cpp`, switch `ts3_swing_correction_fix` (on): after the game's own loop the words it changed are turned round again with integers.
    - **Shown in the running game** (build 80): the load log counts 40,243 of 54,162 marks lost, exactly the number calculated from the disc, with the fix on (57,968 words put right) and off.
      `swing_on_a` (fix on, 4 minutes of play): no deep dip, only the strokes' own -1.6 to -3.5 cm. **Still open:** enough play with the fix on to say that the sinking is gone (one run; without it 3 cases in
      5 minutes and 1 in 3, but other runs had none), and the comparison run (`swing_off_a` was ended after 2.5 minutes, no result).
    - The same way of turning floats round is in 8285C288 (wavelet clips, none on this disc), 82498D60 and 822F8968 (use not read). The general cure belongs into the SDK (lfs / stfs must keep a denormal's bits)
      and concerns every game on it.
    - The strokes' own dips of up to 4 cm (NOTES 65) are something else and stay as on the console.
69. **2026-12-23/24 — Steam Deck: direct calls on Linux (E1) bring nothing here; the hardest court is Madrid Indoor.**
    Deck in Gaming Mode, on its charger, started over ssh, 1280x720, vibration off, no settings changed. Old = the package of 2026-12-22 (`topspin3-native`), merged = the shared SDK 99d87be9
    with game 5fcb091 (`topspin3-shared`: E1, the merge with Knights Contract, our six settings). "Command thread" = processor time a frame of the thread that turns the game's draws into Vulkan.
    - Roland Garros, 3 minutes (`rally_bench.txt`), in turns: old `e1_old0`, `e1_nat1`, `e1_nat2` 12.77 / 12.35 / 12.31 ms, 7.26 / 7.40 / 7.26 W; merged `e1_sh1`, `e1_shb` 12.85 / 12.37 ms, 7.43 / 7.40 W.
    - Madrid Indoor, 1 minute: old `court_08`, `m8_natA_08` 14.25 / 14.32 ms, 7.53 / 7.58 W; merged `m8_shA_08`, `m8_shB_08` 14.29 / 14.30 ms, 7.52 / 7.49 W.
    - E1 is really in the merged build: in the first 4 MB of the program's code 15,029 near calls against 58, and the graphics library alike.
      The merge changed more than E1, so a small effect of E1 alone could be hidden; the clean pair was dropped by the coordinator.
    - 29 courts, 1 minute each, old package (`court_NN`), and Roland Garros: 6.9 to 7.6 W on average, highest reading 8.3 W; 9.8 to 14.4 ms. The two hardest are BNP Paribas Masters (6) and Madrid Indoor (8)
      with 1,913 and 1,851 draws a frame; the others 690 to 1,280. 95 to 98 % of the pictures come at 60, nearly all others at 30 (the game's close shots). Not measured: the odd entries 21 to 39.
    - **Doubles in Madrid is the hardest case found:** old `dbl_nat_d08` 9.76 W (highest 10.75), merged `dbl_sh_d08` 9.67 W (highest 11.19); 14.7 ms, 2,330 to 2,350 draws, processor 3.2 to 3.3 GHz;
      the command thread needs more than 16.7 ms in 2.9 and 4.6 % of the pictures, longest 52 and 59 ms. One run each.
    - F1 of the playbook (`f1_a` to `f1_d`, own driver and game cache, Gaming Mode's `RADV_FORCE_VRS_CONFIG_FILE` set over ssh, not a start through Steam): first start 1,083 pipelines in 7.9 s, second 10 ms,
      first with the variable 7.8 s again, then 10 ms. Nothing is built during play in any of them, because every start prepares all pipelines first. So it costs one longer start, no stutter. F2 not measured.
    - Mistake: a tour of eight courts in one start measured only two. START came while the game doesn't allow a pause, so the match was never left. One start a court, and the pictures looked at, is right.
70. **2026-12-24 — The first run without a window on the PC passed (build `hid1`, `hkeys_a`, 3 minutes); posted arrow keys were the test tool's fault.**
    - SDK switch `--test_run_hidden=true` (SDK commit db6d372b, local, not pushed): the log says "the window stays hidden, no sound, real controllers ignored"; the match plays on, pictures through the
      game are as in a visible run, Escape opens our pause menu and Return chooses in it. Not shown yet: the end of a whole match, the match's speed.
    - The arrow keys did nothing: `tools/post_input.ps1` sent keys without their hardware code, SDL asks Windows for one (`MAPVK_VK_TO_VSC_EX`), and Windows names the number pad's (Down = 50, not E050).
      Now sent with the code and the "extended" mark; not run with the game yet. The pages behind the pause menu and the mouse are therefore not proven in a run without a window.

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

- PC SETTINGS pages (2026-12-19, NOTES 28):
  - A port function as a value list's SelChange: never called (`optr1`, `pcs1a`). Stock action wrapped instead.
  - Refilling a list with the same MappingName: the items keep their first texts (`pcs3a`, every page
    showed DISPLAY's values). The placeholder `MainOptionDefaultCameraTV`: DEFAULT CAMERA's stock text
    "TV" showed through (`pcs7a`).
  - Swapping the drawn string alone: the draw keeps a built picture until node+0x6C says the text changed
    (`pcs8a`); the host now sets that flag.
  - Focusing a hidden row: no focus, A then hit EXIT GAME (`pcs2a`).
  - Fixing the focus in OPTIONS' GotFocus step (`__Action_77`) or in the back step (`__Action_110`): B
    on a value row runs neither (`pcs6a`).
  - `SetStringTableValue`: no visible change (`opts4`). An unknown MappingName empties the list (`optr1`).
  - The questions (NOTES 29): opening the box in the press's own action: Y, B and the keyboard's keys
    closed it at once (`pa1`). Clearing the box's "closed" flag before opening it: the change itself
    reports "closed" (`pa3`); the menu now ignores Value false. Reading the bar text's copy with
    `KeyPromptText`: the port's copies are below 0x40000000, which it doesn't read (`pa5k`).
  - ACHIEVEMENTS / CREDITS: re-showing the rows (visibility false then true) after OPTIONS opened (`pcs6a`);
    numbering the new nodes after the stock ones (game hangs, `of11a`).

- Game speed from the animation constant (2026-12-18): writing the real frame time over the 1/60 s
  constant at 0x820DF7CC before each frame's update (the only 1/60 float in the image; 6 readers,
  build `rt1`). Uncapped, same build, `set_timing.txt`: `rtfree` (with) ~130 FPS median, the first
  match's score resets at ~220 s; `basefree` (without) ~130 FPS, ~215 s; `speed60` 355 s. No
  effect: the speed comes from elsewhere (per-frame steps in the match flow; a point takes ~10 s
  uncapped vs ~15 s at 60, so about 1.5-1.6x at 130 FPS, not 2.2x: part of it is real time).
- Intro flashing as a race between the texture upload and the game's writes (2026-12-18): a check
  after each upload (`texture_reload_written_during_upload`) never fired and the flash stayed
  (`flash6`: 67 legal-screen frames). The cause was freed-then-reallocated memory (NOTES 19).
- Huge triangles as the quad-list geometry shader (2026-12-18): converting quads to triangles on the
  CPU (`vulkan_force_convert_quad_lists_to_triangle_lists`, `tri6`) drew the same wedges. The
  vertices themselves were stale (NOTES 20).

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
