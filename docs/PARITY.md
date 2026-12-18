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
| Picture | Bright triangle on the clay behind the net (wide camera) | to compare with console | `fullmatch1` m010 |
| Picture | Court, players, shadows (Vulkan) | works after SDK fixes | `vk_expadj` 094_m02 |
| Picture | Same-spot compare with console footage | not checked | |
| Frame rate | Title and match at 60 | 60.0 FPS | `boot1`, `vk_expadj` frame stats |
| Timing | Game speed follows the frame rate (1.5x uncapped): 60 Hz vblank required | set | `speed60`, `speed_novsync` |
| Timing | Game speed vs console footage (rally, serve) | not checked | |
| Input | Latency, rumble, all buttons | not checked | |
| Audio | Pipeline: continuous 5.1, real-time rate, no underruns | works | `audio1` |
| Audio | Music, crowd, umpire, effects by ear | needs a listen | `work/audio/audio1_stereo.wav` |
| Movies | All Bink movies | attract, 2K, PAM, legal seen | `boot1` |
| Languages | English, French | works | `match4`, `explore1_fr` |
| Languages | German, Spanish, Italian menus | works | `lang_3/5/6` |
| Languages | German legal screen in English | to compare with console | `lang_3` legal |
| Saves | Created player: save, load in a new run | works | `creator3`, `career1` |
| Saves | Save date in local time | works after SDK fix | `creator4` |
| Input | Name entry: keyboard dialog is PC-keyboard only (console: on-screen keyboard) | differs; Stage B | `creator2` |
| Modes | Career, Tournament, School, Player Creator, Player Area, Options, doubles | not checked | |
| Venues | 35 venues | Roland Garros seen | |
| Online | Fails as a console without Live | not checked | |
| Stability | 2-hour session | not checked | |
