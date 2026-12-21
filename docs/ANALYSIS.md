# Top Spin 3 (Xbox 360): analysis

Written 2026-12-17 from the owner's disc. Everything here was read from the files or measured in a
run named in `NOTES.md`; guesses are marked as such.

## The disc

| | |
|---|---|
| Image | `F:\Xbox 360 Recomps\Top Spin 3 (USA, Europe) (En,Fr,De,Es,It).iso`, 7,835,492,352 bytes, SHA-1 2F095E3A6EE853BB6B5E49CB9A015E8A6ACBEE9F |
| Game partition | XDVDFS at 0xFD90000 (XGD2), 97 files, 3.97 GiB, extracted to `game/` by `tools/extract_iso.py` |
| Title ID / media ID | **545407FF** / **28AA9C46**, disc 1 of 1 |
| Version | 0.0.0.1 (base 0.0.0.1) |
| Regions | 0x00FF00FF: NTSC-U and PAL (not Japan) |
| Developer / publisher | PAM Development / 2K Sports, 2008 |
| `default.xex` | 4,587,520 bytes, SHA-1 8CE027F325A8A2474783D09C7318456D2217A52D |
| `$SystemUpdate` | a dashboard update (su20076000), ignored |
| Title update | **None exists** (owner, 2026-12-17; a web search found none either). The 1:1 target is the disc as it is. |

Record: `config/supported-discs.json`.

## The executable

| | |
|---|---|
| XEX | XEX2, encrypted + compressed; decrypted with `rexgluerd dump-xex` to `work/xexdump/default_82000000_00D30000.bin` |
| Image | 0x82000000, size 0xD30000 (13.2 MB, 1.5x FIFA Street 3), entry 0x82372278 |
| Sections | .rdata 82000400, .pdata 820EA000 (22,152 entries), **.text 82120000-82A3974C (9.1 MB)**, BINK 82A39800 (code), .data 82A50000, BINKDATA, .tls, .XBMOVIE, .idata, .XBLD, .reloc |
| XDK | 2.0.6534 static libraries (LIBCMT, XAPILIB, XMP, XGRAPHC, D3DX9, XHV, XONLINE, XAUDLTCG, D3D9LTCG, VCOMP); imports versioned 2.0.6683 |
| Libraries in the code | Bink (own sections), Havok (`hkx...` class names), an ad client (`game:\AdClient.csv`), PAM's engine (`Pam::System::IO::CFileSystemLocalization`, `PamMesh`, `PamDisplay`), D3DX9 shader assembler (`microcode assembler ...`) |
| CRT | setjmp 0x826DA8B0 (no .pdata, size 0x2CC), longjmp 0x824AE990 (.pdata, size 0x314): the same XDK routines as FIFA Street 3 |
| SEH | `__C_specific_handler` and `RtlUnwind` imported: `generate_exception_handlers = true` |
| VCOMP | OpenMP runtime linked: the game may run parallel loops on several hardware threads |

### Imports (239 names, 488 records: xam.xex 170, xboxkrnl.exe 318)

Checked against the SDK's export tables (`REX_EXPORT` / `REX_EXPORT_STUB` / `REX_HOOK_RAW`):
every import exists. 15 are stubs:

- Online and Live UI (expected, servers are gone): `NetDll_XNetQosLookup`, `XNetRegisterKey`,
  `XNetServerToInAddr`, `XNetUnregisterKey`, `getsockopt`, `XNetLogonGetTitleID`,
  `XamShowAchievementsUI`, `XamShowFriendRequestUI`, `XamShowGamerCardUIForXUID`,
  `XamShowPlayerReviewUI`, `XamUserCreateStatsEnumerator`, `XamVoiceSubmitPacket`.
- `XeCryptMd5Init/Update/Final`: one caller, `sub_8242A720` (formats `%08x%08x%08x%08x`), used
  only by the in-game advertising client's network requests (`sub_8242E8E0`/`sub_8242FBD8` "Writing
  SKU Name", `sub_8243B3A8` "Expected md5 does not match actual md5"). Not saves: harmless offline.

SDK gap found and fixed: `XGetLanguage` always returned English (see Languages).

## Codegen

`config/topspin3_functions.toml` + `config/topspin3_scanned.toml`; codegen takes ~8 s.

| Pass | Functions | Problems | Fix |
|---|---|---|---|
| 1 | 26,032 | 1 unresolved branch (0x826CF3B4 -> 0x826CF3A4) | leaf 0x826CF340 without .pdata, `end = 0x826CF3C0` |
| 2 | 26,033 | none | |
| 3 (scanned) | 26,100 | none; 2nd scan found nothing new | 73 pointer-only functions |
| 4 | 26,102 | none | 2 callback thunks the scanner had missed (boot log 4) |

- One function, 0x82278948 (.pdata size 0xA8DC, 43 KB of PowerPC), produces 1.5 MB of C++ (a
  file-size notice only; it compiles).
- **Byte jump tables:** this game builds switch targets as `lis/addi base; lbzx; add; mtctr; bctr`.
  The base is a code address inside the function, so the pointer scanner took 53 of them for
  function starts. `tools/pick_missed.py` now rejects them. The analyzer handles the tables itself
  (the ones seen are bounds-checked: `cmplwi; bgtlr`).
- **Callback tables built far from their `lis`:** 0x8297C308 fills a table of 10 thunks with
  `lis`/`addi` pairs up to 26 instructions apart; the scanner looked 16 ahead. Now 48.

## Data

| What | Files | Format |
|---|---|---|
| Archives | 73 `.arc` (Global 133 MB, Core 49 MB, one per venue ~30 MB, career/tournament menus, PlayerCreator textures 0.9 + 1.0 GB) | PAM archive: 7 big-endian words (entry count twice, table end), then `PAM-ZLB` (zlib) or `PAM-NIL` (stored), then a table of (name hash, offset, size) triples. Names are hashed, so listing needs the game's hash function. |
| Movies | 7 `.bik` on the disc root (AttractMode 104 MB, footage clips) + more inside archives (`Media\Video\LegalNotes.bik`, `2KSports.bik`, `PAM.bik`, sweat effects) | Bink 1 (`BIKi`), decoded by the game's own Bink code on the CPU |
| Audio | 14 `.fsb` in `Media/Sounds` (crowds per venue size and fill, Music 105 MB) | FMOD Sound Bank 4 (`FSB4`); FMOD sits on XAudio (the `XAudio*` render-driver imports) |
| Fonts | `Game:\Media\Fonts\CourierNew_11_Xenon.xpr` (debug) | XPR |
| Saves | not looked at yet | |
| Shaders | to inventory for Stage B: compiled microcode inside the archives plus a D3DX9 assembler in the exe (`ps_2_0`/`vs_2_0` strings near the video player: some shaders may be assembled at run time) | |

## Languages

- **All five languages are on the one disc image**; there are no per-language folders. The archives
  hold the text, and movies have language variants chosen by suffix (`Eng`, `Fre`, `Ger`, `Spa`, `Ita`,
  and an unused `Jpn`) through `Pam::System::IO::CFileSystemLocalization`.
- **The game picks its language from the console's dashboard language** (`XGetLanguage`, which on a
  360 reads the XCONFIG user language). There is no in-game language option seen yet.
- The SDK returned English always; fixed (`XGetLanguage` = the `user_language` setting). Checked:
  `--user_language=4` gives French legal text and French menus (MENU PRINCIPAL, CHOIX DU MODE...;
  run `explore1_fr`). Ids: 1 English, 3 German, 4 French, 5 Spanish, 6 Italian. German (3), Spanish (5) and
  Italian (6) menus checked too (runs `lang_3/5/6`); the German legal screen stays English.
- Stage B: a Language row in PC SETTINGS that sets `user_language` (RESTART).

## GPU findings so far

- Renders 1280x720 (frontbuffer 1280x720 at `resolution = 720p`). Whether the console renders 720p
  or lower internally is not known yet (to compare with footage).
- **Vertex fetch constants carry CPU addresses** (0xC0100100) of physical memory. The console's GPU
  uses 29 address bits; the SDK dropped those draws. Fixed in the SDK (`gpu_vfetch_physical_address`).
- **Vulkan texture exp_adjust** (Forza 3's SDK fix `a3221785`) is needed: without it the court and
  the players are black on Vulkan; D3D12 was right.
- Title screen and match: a locked 60 FPS on the RTX 4090 (Vulkan, FSI, 1x).

## Timing (to measure, tennis is timing-critical)

- `vsync = true`, vblank from the display; the game shows 60.0 FPS in the menus and the match.
- To find: whether the simulation steps per vblank, per frame or by the time base (decides how
  frame rates above 60 can keep the game speed); stopwatch a point and a replay against console
  footage; input latency from a pad press to the swing.
- Found (NOTES 56, from the code): one 1/60 s step a picture in rallies, two in cut scenes; no clock and no catch-up.
