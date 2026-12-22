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
| PC menus | PC SETTINGS + EXIT GAME in the main menu (`ts3_pc_menu_rows`, on; off = console) | works; OPTIONS' rows all keep their text (`ts3_pc_rows_keys`); ACHIEVEMENTS hidden (`ts3_hide_achievements`; console: shown) | `rows5`..`rows12`, `ach1` (NOTES 28, 34) |
| PC menus | PC SETTINGS pages drawn by the game (its rows, slide, arrows, bar) | 6 pages, live changes, back and forth | `pcs17a` (NOTES 28) |
| PC menus | PC SETTINGS Apply / leave / Restore defaults in the game's YES / NO box | held until X + YES; B asks, NO reverts; Y restores; no restart rows (render scale: ~2 s frozen picture while the GPU state is rebuilt) | `pa6b`, `pa6k` (NOTES 29) |
| PC menus | The same two rows in the pause menu | work but not drawn yet; only pack objects draw (swap test), table entries stop the game | `pause4`, `pausel1`, `pswap1`, `ptab1` (NOTES 22) |
| Shaders | Cold start, whole tour: shaders built during play | 0 in 11 chunks; 0 held frames | `xps_*` (NOTES 17) |
| Frame rate | Uncapped game speed | ~1.6x fast; console rate (vsync 60) stays the default | `basefree`, `rtfree`, `speed60` |
| Frame rate | REMOVED 2026-12-21 (NOTES 57): 120 (smoothed), `frame_interpolation` (option, off; 100 Hz displays and up): each frame replayed blended, then as is | 120 presents a second; same score at 20 s / 240 s as `speed60`; exact replay identical (0.00 diff), motion per present halved; no wedges | `interp_timing`, `interpx2`, `interp2` (NOTES 32) |
| Input | Keyboard play (`mnk_mode`, on): Top Spin 2 PC keys on the console's buttons | menus to match and pause by keys | `kb1`, `fin3_keys` (NOTES 25) |
| Input | Mouse in the game's menus (`ts3_menu_mouse`, on; off = pad-only as on the console) | hover moves the focus, click picks, Escape back; pause menu too; not the player / venue pickers | `mouse4`, `fin3_mouse`, `plan6a` (NOTES 26, 35) |
| Input | Escape on a message box (CANCEL) and in the pause menu (open / close) | works; START 2 s after a serve is ignored by the game (pad too) | `plan6b`, `plan6d` (NOTES 35) |
| Frame rate | REMOVED 2026-12-21 (NOTES 57): 120 (smoothed) with the overlay, at 16:9 and 21:9 | overlay, HUD, menus right; the 21:9 fly-over band is fixed (replays drew half-written vertex data): 0 of 316 pictures, was 9 of 311 | `iov169`, `iov219`, `flyon1`, `flyon2`, `flyon169` (NOTES 32) |
| Input | Key names in the game's prompts while the keyboard is in use (`ts3_key_prompts` auto; pad = console) | footers and pause menu | `kp7`, `fin2_keys` (NOTES 27) |
| Display | Internal resolution set from the display on install (console: 720p) | 1440p -> 2x | `inst3` (NOTES 25) |
| Display | Picture shape (`aspect_ratio`, 16:9 = console): 21:9 / 32:9 Hor+, the 2D layer kept in shape, sides filled | court and crowd wider, scoreboard and markers in shape, match HUD at the edges, menus centred | `wide2`, `wide3`, `wide329` (NOTES 31) |
| Display | 16:10 window: the 16:9 picture with bars (SDK `video_mode_follows_window` false) | frontbuffer 1280x720, not stretched | `ar1610c` (NOTES 31) |
| Display | Pause menu at 21:9 | centred; the scoreboard moves toward the middle while paused | `wpause` (NOTES 31) |
| PC menus | The pause menu is the port's (`ts3_pause_menu`, on; off = the console's): same rows and actions, plus PC Settings and Quit to desktop | works in a match; Top Spin School not run yet. Differs: a camera change is kept however you leave (console: B drops it); the scoreboard is hidden behind it (`ts3_pause_hide_hud`) | `pmenu1`, `pmenu2_t2`, `p4k_b`, `dkeys_c` (NOTES 58) |
| Overlay | Performance overlay (SDK; Off by default): Top Spin 3's theme, the game's Enigmatic_22 font, top left, HUD areas | 16:9, 16:10, 21:9, 32:9 | `ar169`, `ar1610`, `wide2`, `wide329` (NOTES 30) |
| Input | PlayStation / Switch prompts (`ts3_key_prompts`): the game's footers with that set's buttons (Switch: A / B as on the pad) | assign and venue footers | `pp_ps`, `pp_nin` |
| Shaders | SDK offline pipelines (`vulkan_offline_pipelines`) | off: 28 s more at start, 39 builds in play vs 1 with the port's recipe | `offc1` vs `stockc1` (NOTES 33) |
| PC menus | The two rows in the pause menu, objects shared from stock rows (research switch) | drawn, but stock rows lose their text: needs objects of their own | `pshare1` (NOTES 22) |
| Frame rate | Match speed by the clock (`ts3_step_clock`: off = console, slow, both) | not run yet; tests in NOTES 56 | code only |
| Input | Mouse cursor in the menus' style (`menu_cursor`, on; off = the system's arrow) | not run yet (NOTES 57) | code only |
