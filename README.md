# Top Spin 3 PC port (Xbox 360 static recompilation)

Work in progress, local only. Static recompilation of the Xbox 360 game Top Spin 3 (2K Sports / PAM
Development, 2008) to a native Windows program with the ReXGlue SDK. No game files are included:
you need your own disc image (`config/supported-discs.json` lists the one supported).

See [PLAN.md](PLAN.md), [NOTES.md](NOTES.md), [docs/ANALYSIS.md](docs/ANALYSIS.md), [docs/PARITY.md](docs/PARITY.md).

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
