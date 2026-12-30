# Status

[Back to the README](../README.md)

Exhibition matches, 4K, 21:9, 120 FPS smoothed and Steam Deck 60 FPS work, while full career checks, a court-sinking fix and remaining courts stay open. As of version work in progress. The numbers are our own estimates, not measurements: they say how finished a part is, with what is still open.

The overall bar in the README is the weighted mean of the areas (their share stands in the heading), and an area is the weighted mean of its parts: x1 an extra, x2 important, x3 essential.

✅ done · 🔧 in progress · 🗺️ planned

### Core game (45%)

| | Part | Progress | Weight | What it means |
|---|---|---|---|---|
| 🔧 | **Matches and career** | ![70%](progress/70.svg) | x3 | Menus, exhibition matches, saves, five languages and every offline mode's opening screens work. Full career play, every venue, movies and controller rumble still need checking. |
| 🔧 | **Graphics and fixes** | ![85%](progress/85.svg) | x3 | Matches look crisp and clean, including fixed shadows at 120 FPS and clean 21:9 camera fly-overs. A fix for players occasionally sinking into the court still needs verification. |
| 🔧 | **Sound and dialogs** | ![80%](progress/80.svg) | x2 | Match audio works and system dialogs and the on-screen keyboard accept controller input. Listening checks by ear and testing dialogs with a real controller remain open. |
| ✅ | **First-start setup** | ![100%](progress/100.svg) | x2 | Checks your disc, installs the game, prepares shaders, creates shortcuts with the game's icon and picks a matching resolution for your display. |

### Platforms and input (15%)

| | Part | Progress | Weight | What it means |
|---|---|---|---|---|
| 🔧 | **Windows** | ![85%](progress/85.svg) | x3 | Runs smoothly on Windows at 60 FPS and 120 FPS smoothed. Final visible-window cursor, focus and speed checks and a public download remain open. |
| 🔧 | **Steam Deck and Linux** | ![75%](progress/75.svg) | x3 | Native Linux build runs smoothly at 60 FPS across 29 courts on Steam Deck with low battery draw. Checking the remaining 10 courts, indoor doubles slowdown and launching through Steam remain open. |
| 🔧 | **Keyboard, mouse and controllers** | ![75%](progress/75.svg) | x2 | Keyboard play, mouse in menus and player or venue pickers, and text key prompts work. PlayStation and Switch controllers, clicking venue icons and checking the menu cursor look remain open. |

### Performance (15%)

| | Part | Progress | Weight | What it means |
|---|---|---|---|---|
| ✅ | **No shader stutter** | ![100%](progress/100.svg) | x3 | Shaders are prepared at install and rebuilt after a driver update, with zero shaders built during play on Windows and Steam Deck. |
| 🔧 | **Frame rate and pacing** | ![80%](progress/80.svg) | x3 | Holds console-accurate 60 FPS and offers a 120 FPS smoothed option at normal match speed. Keeping match speed normal when a PC dips below 60 FPS is still being checked. |
| 🔧 | **Steam Deck speed** | ![80%](progress/80.svg) | x2 | Most courts hold a locked 60 FPS on Steam Deck. Heavy indoor doubles matches still see occasional slow frames. |

### Graphics options (12%)

| | Part | Progress | Weight | What it means |
|---|---|---|---|---|
| 🔧 | **Resolution and wide screens** | ![90%](progress/90.svg) | x3 | Internal resolution scales cleanly up to 4K without seams, and 21:9 widens the court with the match HUD at the edges. 16:10 and 32:9 support remains open. |
| 🔧 | **Anti-aliasing** | ![50%](progress/50.svg) | x2 | The console's built-in 2x MSAA and higher internal resolutions work. Extra MSAA levels are not implemented. |
| ✅ | **Performance overlay** | ![100%](progress/100.svg) | x1 | Scoreboard-styled overlay using the game's own font works across standard and wide screens. |

### Player features (13%)

| | Part | Progress | Weight | What it means |
|---|---|---|---|---|
| 🔧 | **In-game PC SETTINGS and Exit** | ![90%](progress/90.svg) | x3 | Game-drawn settings and Exit Game live in the main menu with Apply, Discard, Defaults and live resolution changes. Mouse support on option pages remains open. |
| 🔧 | **Pause menu** | ![90%](progress/90.svg) | x2 | A cleaner in-match pause menu works on PC and Steam Deck across languages and 4K. Final arrow-key and mouse checks remain open. |
| 🔧 | **RecompLauncher** | ![85%](progress/85.svg) | x2 | Ready for RecompLauncher with disc checks, settings sync and save handling. A test inside RecompLauncher itself is still open. |
