# Top Spin 3 PC port (Xbox 360 static recompilation)

**Work in progress.** A static recompilation of the Xbox 360 game Top Spin 3 (2K Sports / PAM
Development, 2008) to a native Windows program, with the ReXGlue SDK. It is not finished, there are
no releases, and nothing here promises that it will work on your PC.

**Bring your own disc.** This repository holds no game files, generated code, art or text from the
game. You need your own copy of the game, dumped to a disc image (`config/supported-discs.json` lists
the one supported). Not affiliated with 2K, PAM Development or Microsoft.

Where it stands: see [PLAN.md](PLAN.md) (the plan and current state), [NOTES.md](NOTES.md) (boot log,
what was tried), [docs/PARITY.md](docs/PARITY.md) (checks against the console) and
[docs/ANALYSIS.md](docs/ANALYSIS.md).

## Building

Needs Visual Studio 2022 Build Tools (clang-cl), CMake and Ninja, Python 3. Clone with submodules:
`git clone --recursive https://github.com/Simon3Sarkis/top-spin-3-pc-recomp.git`.

```powershell
# Extract your disc (once)
python tools\extract_iso.py "<your Top Spin 3 .iso>" game
# Configure (SDK only on a fresh clone), build the recompiler, generate the code
.\devenv.bat cmake --preset win-amd64-relwithdebinfo
.\devenv.bat cmake --build out/build/win-amd64-relwithdebinfo --target rexglue
third_party\rexglue-sdk\out\win-amd64\rexgluerd.exe --force codegen topspin3_manifest.toml
# Reconfigure with the generated sources and build
.\devenv.bat cmake --preset win-amd64-relwithdebinfo
.\devenv.bat cmake --build out/build/win-amd64-relwithdebinfo
# Scripted run
& .\tools\run_script.ps1 -Script tests\input\match_quick.txt -Name try1
```

## Installing (first start)

Started without a game next to it, `topspin3.exe` opens a small setup window: pick your disc image
(it is checked by its game program, so any good dump of the supported disc works; another game or
version is refused before anything is copied) and an install folder (default
`%LOCALAPPDATA%\Programs\Top Spin 3`). It copies the program there, extracts the disc into `game\`,
prepares every shader, makes the icon from the game's own title image and a Start menu and desktop
shortcut, then offers Play. Later starts go straight into the game, borderless fullscreen at the
monitor's resolution. After a new graphics driver, a small window redoes the shaders before the game
starts. The settings are in PC SETTINGS in the game's main menu. `tools\setup_proof.ps1` tests all of
this into `work\`.
