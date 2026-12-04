# ChopShop — working notes

A loop slicer and pattern sampler (VST3 + Standalone), JUCE 8.0.4, C++17, Windows only.
Since 1.7 the product is called **Chopcorn** (`Chopcorn.vst3`, `Chopcorn.exe`, `%APPDATA%\Chopcorn`); the code, the
CMake targets, the build folders and the repository keep the name ChopShop.
README.md is for users. The notes for working on the code are in `docs/`:

| File | What it holds |
|---|---|
| `docs/architecture.md` | Source files, threads, signal flow, state format, rules for the audio thread |
| `docs/ui-layout.md` | Every screen's layout from the design file: boxes, sizes, colours, icons |
| `docs/decisions.md` | Choices made where the spec or the design said nothing |
| `docs/status.md` | What is checked, what is not, what is not built |
| `docs/spec-original.md` | The original specification (HANDOFF); the target, not a record |

## Build and test

```powershell
. .\env.ps1                                            # toolchain from E:\chopshop-tools onto PATH; git needs it too
.\build.ps1 -Test -BuildDir E:\chopshop-build-X.Y.Z    # configure, build, run the six tests
.\build.ps1 -Target ChopShopUiTest -BuildDir ...       # one target
.\debug-test.ps1                                       # Debug build + tests; fails on any JUCE assertion or leak report
```

- Always pass `-BuildDir`; the default folder no longer exists. A new folder takes about 6 minutes.
- `ChopShopUiTest.exe <folder>` writes a PNG per screen and `00_icons.png`; run it from the output folder.
- pluginval is a GUI program: `Start-Process E:\chopshop-tools\pluginval\pluginval.exe -ArgumentList '--strictness-level','10','--validate-in-process','--validate',"<vst3>" -RedirectStandardOutput pluginval.log -Wait -NoNewWindow`. The last log line is `SUCCESS` when it passes.

## Rules

- Each version builds into its own `E:\chopshop-build-X.Y.Z` and is archived to `E:\ChopShop-versions\vX.Y.Z\` (VST3, Standalone, zip, `SOURCE.txt` with the commit). Never overwrite an old build.
- Release steps: bump `VERSION` in CMakeLists.txt, build in a new folder, six tests and pluginval strictness 10, archive, commit.
- Push, tag or release only when the owner asks; CI minutes cost money. Ask before copying the VST3 into the system VST3 folder.
- Never claim something was checked when it wasn't; write "not checked".
- No SuperSlicer or Virtual Riot names, logos, screenshots or sounds in the product. The reference folder `../ref` never goes into the repo or the plugin.
- `Player::process` and the effects allocate nothing and only try-lock.
- Randomness is hash-seeded, so a drag to the DAW renders exactly what played.
- Pattern presets are saved by index: keep old indices, append new ones.

## Design file

Figma file `FbFR6molj88A6wdxqj49jt`. The Starter plan allows few reads a month, so read the whole page in one export
rather than node by node. Icons are SVG files in `Resources/icons`, built in as `ChopShopIcons`; replace a file to change an icon.
