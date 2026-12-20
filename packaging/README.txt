Top Spin 3: PC port
===================

A static recompilation of the Xbox 360 version of Top Spin 3 into a native Windows and Linux program (Steam Deck included).
It contains no game files: you need your own copy of the game (Xbox 360, USA / Europe), as a
disc image (.iso) or a folder with its files (default.xex).

With RecompLauncher
-------------------
Add the game, give Easy Setup your disc image or folder, press Play. The launcher keeps the
saves (its data folder) and the settings (topspin3.user.toml) and shows the PC settings on the
game's page. The shader cache can be cleared there.

Without it
----------
Start topspin3.exe. A small setup window asks for your disc image, installs the game, prepares
the shaders and makes shortcuts. Because of portable.txt, saves and caches stay next to the
program, in "userdata".

Linux and Steam Deck
--------------------
The tarball and the AppImage hold the same folder. Start AppRun (or the AppImage) with your game:
  ./AppRun --game_data_root=/path/to/TopSpin3.iso
(or put game_data_root = "/path/to/TopSpin3.iso" in topspin3.user.toml). Saves, settings (topspin3.user.toml), shaders and logs
go to ~/.local/share/topspin3, or to RecompLauncher's data folder when it starts the game. Needs
glibc 2.39 or newer, a CPU with AVX2 and Vulkan 1.1.

Settings
--------
PC SETTINGS in the game's main menu, under OPTIONS. Your choices go to
topspin3.user.toml; topspin3.toml holds the shipped defaults and is replaced by an update.

Logs are in "logs". The project and its source: https://github.com/Simon3Sarkis/top-spin-3-pc-recomp
