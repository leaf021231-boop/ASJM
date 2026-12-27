# ASJM

Active Squeeze and Jiggle Model for Shadow of the Tomb Raider

ASJM keeps secondary motion running across animation changes. The solver remembers displacement and velocity between frames. When the character switches animations, the adapter can discard an abrupt change in the input velocity while allowing existing movement to settle naturally.

This repository contains the MIT-licensed solver, tests, and integration code for the public ASJM 1.1.2 release. It does not include the game, outfit meshes, texture packs, private experiments or a prebuilt executable.

## For players

[ASJM 1.1.2 installation and checksums](https://github.com/leaf021231-boop/ASJM/releases/tag/v1.1.2)

| Your setup | Download |
| --- | --- |
| Already using ASJM 1.1 or 1.1.1, with or without Heel Sounds | [1.1.2 hotfix](https://github.com/leaf021231-boop/ASJM/releases/download/v1.1.2/ASJM-1.1.2-Hotfix.zip) |
| Installing for the first time | [1.1.2 Windows x64 runtime](https://github.com/leaf021231-boop/ASJM/releases/download/v1.1.2/ASJM-1.1.2-Runtime.zip) |
| Want optional heel audio and don't have the public bank | [Heel Sounds bank](https://github.com/leaf021231-boop/ASJM/releases/download/v1.1.2/ASJM-1.1.2-Heel-Sounds-Bank.zip) |

Close the game and panel, back up your ASJM folder, then merge the downloaded ASJM folder beside SOTTR.exe. The hotfix and full runtime both include the sound plug-ins. Skip the old Heel Sounds Runtime, which would overwrite the fix.

**Requires one separately obtained ASJM Barefoot, Low or High outfit pack.** No outfit packs are included in this repository or release.

Keep one outfit enabled in Mod Manager. ASJM identifies the installed models even if the ZIP has a Nexus date, a (CHOOSE ONE) label or a custom name. Close Mod Manager, open ASJM-Tactical.exe and click **Refresh mods** before launching.

### Optional mods

- **Heel Sounds** — enable the bank ZIP in Mod Manager or put its PCM file in the ASJM folder. Use one method. Existing public banks still work. The Footwear tab shows the source and volume for Low or High with lift enabled.
- **[Leather Harness](https://www.nexusmods.com/shadowofthetombraider/mods/567)** — install one v1 edition, Boots or Barefoot. Leave the original installed **and disabled**. Turn on the fitted harness in Footwear. Your ASJM outfit determines the shoes.
- **[Legend Makeup](https://www.nexusmods.com/shadowofthetombraider/mods/563)** and **[Female Animations](https://www.nexusmods.com/shadowofthetombraider/mods/570)** — install the originals through Mod Manager and choose them in the Mods tab. For one-click switching, keep Mod Manager 1.13.0 beside SOTTR.exe or up to two folders below it.

Close Mod Manager after making changes and click **Refresh mods**. The hotfix and runtime go directly into the game folder. Only the outfit and optional mods go through Mod Manager.

The code download is for developers. To play ASJM you need the Windows runtime and one compatible Mod Manager outfit pack. This source tree alone cannot be installed in Mod Manager. Only use release files whose origin and contents you trust.

The public integration targets the Steam Windows x64 build 1.0.492.0, Tomb Raider Mod Manager 1.13.0, and .NET 8 x64. The three footwear configurations are barefoot, a 2 cm platform with an 11 cm rear height, and a 5 cm platform with a 16 cm rear height.

The Windows panel manages preferences, checks outfit compatibility and starts the game on request. It uses the TR Reboot Hook Tool launch mechanism to load a native DLL in the game process. The native code modifies presentation at runtime. Read [the integration notes](INTEGRATION.md) before using it.

## Build the solver

The portable C11 solver and tests work independently of Windows, the game, the mod manager and the optional asset packs. Use a C11 compiler with a math library and CMake 3.16 or later.

~~~sh
cmake -S . -B build
cmake --build build --config Release
cd build
ctest -C Release --output-on-failure
~~~

The tests exercise time integration, damping, input validation, motion continuity, maximum travel, repeated frames, a change of actor and the two example torso rigs.

## Use the API

Keep one zero-initialized Motion per actor and body region. Supply a right-handed orthonormal basis, seconds for the time step, world velocity in metres per second and angular velocity in radians per second. Set positive softness and a travel limit in millimetres. The output contains six three-axis offsets in millimetres.

- asjm_step returns 1 after advancing, 0 for a repeated frame and a negative value for invalid data or a frame that arrived out of order.
- REBASE skips one measured velocity difference while preserving simulated movement. CUT resets the state for a discontinuity.
- asjm_sample evaluates the deformed surface at a point on the unit hemisphere.
- tactical.h demonstrates how to add offsets to a clean model-space pose without accumulating the same correction twice.

See [the motion test](tests/motion_test.c) for a minimal example.

## Source layout

| Directory | Contents |
| --- | --- |
| solver | Core physics and a host-side example adapter |
| tests | Standalone tests with synthetic inputs |
| native/common | Shared outfit, bow contact, lighting and animation logic |
| native/Barefoot, native/Low, native/High | Windows integration for each footwear option |
| native/SoundLow, native/SoundHigh | Optional audio variants for Low and High |
| panel | Changes to the upstream .NET launcher |
| notices | Upstream copyright and license notices |

## Credits and license

ASJM code is available under [MIT](LICENSE). The panel builds on [TR Reboot Mod Tools](https://github.com/arcusmaximus/TrRebootModTools) by arcusmaximus. The native integration uses [Microsoft Detours](https://github.com/microsoft/Detours). Their MIT notices are preserved under notices. Hooh's Heelz inspired the joint compensation approach.

The license covers the code contributed to this project. The game and third-party assets remain with their respective owners. The original body, harness, makeup, animations, shoes and sound packs are separate works. No rights to redistribute them are granted here. This is an unofficial community project.
