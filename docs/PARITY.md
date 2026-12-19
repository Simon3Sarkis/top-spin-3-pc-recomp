# Top Spin 3: 1:1 checklist (Stage A)

Each row: state (works / differs / broken / not checked), the run that shows it, the reference used.
Reference: Xenia Canary in `work/xenia` (vsync on, scale 1, readback off) and console footage.

| Area | Item | State | Evidence |
|---|---|---|---|
| Boot | Legal, 2K, PAM, attract movie, title | works | `boot1` (2026-12-17) |
| Boot | Legal screen shown again between attract clips | not checked vs console | `boot1` 30 s, 50 s |
| Menus | Main menu, exhibition setup flow | works | `match4` |
| Match | Live singles match, score, replays, banners | works | `match4`, `vk_expadj` |
| Match | Full match to the end (3 sets of 3) | works, no crash, clean log | `fullmatch1` |
| Frame rate | Close-ups, replays, stats screens at 30 (the game waits 2 vblanks), gameplay 60 | game's own choice; confirm with footage | `speed60` |
| Picture | Bright and dark triangles on clay (skid marks drawn from stale vertex data) | fixed (SDK `gpu_reupload_xps_window`) | `tri15` vs `tri5`, NOTES 20 |
| Picture | Court, players, shadows (Vulkan) | works after SDK fixes | `vk_expadj` 094_m02 |
| Picture | Same-spot compare with console footage | not checked | |
| Frame rate | Title and match at 60 | 60.0 FPS | `boot1`, `vk_expadj` frame stats |
| Timing | Game speed follows the frame rate (1.5x uncapped): 60 Hz vblank required | set | `speed60`, `speed_novsync` |
| Timing | Game speed vs console footage (rally, serve) | not checked | |
| Input | Latency through the game: menu 52-57 ms (3 frames), pause 302 ms, serve 389-419 ms | measured; console figures to compare | `lat1`, `lat2` |
| Input | Rumble, all buttons | not checked | |
| Audio | Pipeline: continuous 5.1, real-time rate, no underruns | works | `audio1` |
| Audio | Music, crowd, umpire, effects by ear | needs a listen | `work/audio/audio1_stereo.wav` |
| Movies | All Bink movies | attract, 2K, PAM, legal seen | `boot1` |
| Movies | Single frames of the previous movie (legal screen) during the intros | fixed (SDK `invalidate_gpu_caches_on_alloc`) | `flash1` vs `flash9`, NOTES 19 |
| Languages | English, French | works | `match4`, `explore1_fr` |
| Languages | German, Spanish, Italian menus | works | `lang_3/5/6` |
| Languages | German legal screen in English | to compare with console | `lang_3` legal |
| Saves | Created player: save, load in a new run | works | `creator3`, `career1` |
| Saves | Save date in local time | works after SDK fix | `creator4` |
| Input | Name entry: on-screen key grid for the pad (console keyboard looks different) | works; look is Stage B | `pad_kb4` |
| Modes | Player Creator, Player Area, Options | works | `creator3`, `tour_area`, `opts1` |
| Venues | 35 venues | All 40 entries of Exhibition's venue list load and play a point (clay, grass, hard, carpet, indoor, night); entries 6 and 7 both show BNP Paribas Masters (to check: the list or the tour) | `tour_venues_1..5` (tv1-tv5, 2026-12-18) |
| Stability | 2-hour session | not checked | |
| Modes | Tournament: setup, save, bracket, match | works | `tour_tournament2` |
| Modes | Top Spin School: intro, lessons menu, court | works | `tour_school` |
| Modes | Career: brief, opponents, first match (grass) | works | `tour_career` |
| Modes | Exhibition doubles (3 CPUs) | works | `tour_doubles2` |
| Modes | Xbox LIVE: sign-in question, back to menu | as a console without Live | `tour_live2` |
| Input | System message box and keyboard with a pad | works (scripted pad); B on a box = last button | `pad_cancel4`, `pad_kb5` |
| Display | Console 1080p mode: the game draws 1280x720 and the console scaled it | PC SETTINGS offers 720p x 1/2/3/4 only | `res1080` |
| Display | 3x internal (3840x2160): same pictures, sharper, no seams | works | `s3_v1` vs `xps_v1` |
| PC menus | PC SETTINGS + EXIT GAME in the main menu (`ts3_pc_menu_rows`, on; off = console) | works; with it on, OPTIONS' ACHIEVEMENTS and CREDITS are unseen (open) | `rows5`..`rows12`, `of10b` (NOTES 28) |
| PC menus | PC SETTINGS pages drawn by the game (its rows, slide, arrows, bar) | 6 pages, live changes, back and forth | `pcs17a` (NOTES 28) |
| PC menus | PC SETTINGS Apply / leave / Restore defaults in the game's YES / NO box | held until X + YES; B asks, NO reverts; Y restores; no restart rows (render scale: ~2 s frozen picture while the GPU state is rebuilt) | `pa6b`, `pa6k` (NOTES 29) |
| PC menus | The same two rows in the pause menu | work but not drawn yet | `pause4`, `pausel1` |
| Shaders | Cold start, whole tour: shaders built during play | 0 in 11 chunks; 0 held frames | `xps_*` (NOTES 17) |
| Frame rate | Uncapped game speed | ~1.6x fast; console rate (vsync 60) stays the default | `basefree`, `rtfree`, `speed60` |
| Input | Keyboard play (`mnk_mode`, on): Top Spin 2 PC keys on the console's buttons | menus to match and pause by keys | `kb1`, `fin3_keys` (NOTES 25) |
| Input | Mouse in the game's menus (`ts3_menu_mouse`, on; off = pad-only as on the console) | hover moves the focus, click picks, Escape back | `mouse4`, `fin3_mouse` (NOTES 26) |
| Input | Key names in the game's prompts while the keyboard is in use (`ts3_key_prompts` auto; pad = console) | footers and pause menu | `kp7`, `fin2_keys` (NOTES 27) |
| Display | Internal resolution set from the display on install (console: 720p) | 1440p -> 2x | `inst3` (NOTES 25) |
