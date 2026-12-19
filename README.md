# Top Spin 3: PC port

A static recompilation of the Xbox 360 version of Top Spin 3 (PAM Development / 2K Sports, 2008) into a
native Windows program, built with a fork of the
[ReXGlue SDK](https://github.com/Simon3Sarkis/fifa-street-3-rexglue-sdk). It is made the same way as the
[FIFA Street 3](https://github.com/Simon3Sarkis/fifa-street-3-pc-recomp) and
[Forza Motorsport 3](https://github.com/Simon3Sarkis/forza-motorsport-3-pc-recomp) ports.

**Work in progress.** There are no releases or downloads yet.

## What it aims for

- **The Xbox 360 game, 1:1:** it plays and looks like it does on the console before anything is added.
- **A native PC install:** a small setup window checks your disc, installs the game, prepares the shaders
  and makes shortcuts. After that it starts like any PC game, under the game's own name and icon.
- **No shader stutter:** every shader is prepared at install, and again after a graphics driver update.
- **High resolutions:** the display's own resolution, up to 4K and beyond.
- **PC settings in the game's menus:** PC SETTINGS and EXIT GAME, applied without restarting.
- **Mouse, keyboard and controllers:** keys after Top Spin 2's PC version, the mouse in the game's menus.
  Xbox, PlayStation, Switch and Steam controllers, with prompts that match the device in use.
- **60 FPS by default**, and higher once the game's fixed-step timing is reworked.
- Later: ultra-wide screens and the Steam Deck.

## Where it stands

- Menus, exhibition matches and every venue run. They are checked against the console in
  [docs/PARITY.md](docs/PARITY.md).
- The installer works. Pick a disc image or extracted folder; a different version is refused. It
  prepares the shaders, makes shortcuts and sets the internal resolution from your display. Later
  starts are borderless at the monitor's resolution.
- Shaders are ready ahead of time, with no builds during play. A new graphics driver redoes them at
  start.
- The internal resolution goes up to 4x (3x is 4K) without seams.
- The keyboard plays the game. The mouse picks items in the game's own menus. While you use them, the
  game's prompts name your keys. Controllers beyond Xbox wait for the shared input layer.
- It runs at the console's 60 FPS. Uncapped, the game runs too fast. PC SETTINGS and EXIT GAME in the
  main menu are behind a switch; the pause-menu copies aren't drawn yet.

Details are in [PLAN.md](PLAN.md), [NOTES.md](NOTES.md) and [docs/PARITY.md](docs/PARITY.md).

## Bring your own game

**No game files are in this repository**, and nothing generated from them. You need your own copy of the
game. [config/supported-discs.json](config/supported-discs.json) lists the version the port is built
from.

## Building

Needs Visual Studio 2022 Build Tools (clang-cl), CMake, Ninja and Python 3.

```powershell
git clone --recurse-submodules https://github.com/Simon3Sarkis/top-spin-3-pc-recomp
# Extract your disc (once)
python tools\extract_iso.py "<your Top Spin 3 .iso>" game
# Configure, build the recompiler, generate the code
.\devenv.bat cmake --preset win-amd64-relwithdebinfo
.\devenv.bat cmake --build out/build/win-amd64-relwithdebinfo --target rexglue
third_party\rexglue-sdk\out\win-amd64\rexgluerd.exe --force codegen topspin3_manifest.toml
# Reconfigure with the generated sources and build
.\devenv.bat cmake --preset win-amd64-relwithdebinfo
.\devenv.bat cmake --build out/build/win-amd64-relwithdebinfo
```

License: GPL-3.0 (see [LICENSE](LICENSE)). Top Spin 3 belongs to Take-Two Interactive (2K Sports). This
project is not affiliated with Take-Two, 2K, PAM Development or Microsoft.
