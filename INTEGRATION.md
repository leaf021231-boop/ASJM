# Windows integration notes

This tree separates the independently buildable solver from the Windows integration. It tracks the public ASJM 1.1.2 configuration. It excludes the later private build.

## Launcher

The files in panel are an overlay for the HookTool project in [TR Reboot Mod Tools at a79c48b](https://github.com/arcusmaximus/TrRebootModTools/tree/a79c48b75f1ffaaf623dc73a625211bf98ff0504). Use a disposable copy of that revision and retain its dependencies and notices. Copy the four files from panel into the upstream HookTool directory. Build HookTool.csproj with the .NET SDK targeting .NET 8 and PublishAot set to false. The other upstream projects, controls and resources come from that checkout.

The launcher checks the targeted game executable, the selected footwear pack and the native DLL hashes. The hashes in Panel.cs refer to the published 1.1.2 build. A source rebuild may differ. Preserve integrity checks and document the exact artifacts used for any new release.

## Native side

Compile Tactical.c from exactly one variant with solver/asjm.c. Include that variant directory, native/common, solver, the matching local calibration directory and the upstream Detours headers. The reference compiler was Zig 0.14.1 targeting Windows x64. The upstream Detours submodule revision is 4b8c659f549b0ab21cf649377c7a84eb708f5e68.

The native integration needs four generated calibration inputs per variant. They are excluded from this repository pending review of the underlying asset permissions. Their reference SHA-256 values are recorded in native/profile-sha256.json.

| Input | Purpose |
| --- | --- |
| h2data.inc | Per-animation pose corrections and scene identifiers |
| pads.inc | Sole, platform and heel contact samples |
| samples.inc | Fitted body surface samples for contact |
| lightfit.inc | Lighting response of the fitted geometry |

The full Windows mod cannot be reproduced from this checkout alone. The portable solver and its tests do not need any of these inputs.

## Runtime behavior

The panel reads local mod records, applies selected options, writes settings and logs, and launches the game when requested. The game integration uses DLL injection and in-process callbacks to update presentation. The executable check is specific to Steam build 1.0.492.0. Do not use these offsets on other game builds.

Do not upload game archives, third-party mod files, saves, logs, personal configuration, local paths or private builds in issues or pull requests. Use synthetic input for solver reports where possible.

## 1.1.2 optional heel audio

Build Barefoot, Low and High as usual. Also build SoundLow and SoundHigh from
their own Tactical.c, adding the corresponding Low or High include path after
the sound variant and using the same local calibration inputs. Link ole32
and user32. Use ASJM-Sound-Low.dll and ASJM-Sound-High.dll as output names.
Set hashes (Barefoot, Low, High) and soundHashes (empty, SoundLow, SoundHigh)
in Panel.cs to the uppercase SHA-256 values of the actual outputs before
compiling the panel. The unchanged public 1.0 PCM bank is distributed separately.
The panel checks two decompressed model resources (321713 and 321421) in each
enabled mod archive. The hashes in outfitIds are for the public 1.1 outfit
ZIPs. Update them for changed models. Pass the selected index and actual
marker name via the launch-only ASJM_OUTFIT_111 environment variable.
The native guard checks that the pair still exists before activating.

### Bank selection

The panel checks the size and SHA-256 of the public PCM data. A verified
loose PCM in the ASJM folder has priority. Otherwise it searches enabled
Mod Manager archives for the same uncompressed payload. Disabled entries
are ignored for playback. The launch-only ASJM_BANK_112 variable carries
the decimal byte offset, a vertical bar and the filename. Offset zero
selects a loose PCM. A positive offset selects a Mod Manager TIGER in the
game folder. The worker checks the filename, bounds and payload CRC before
playback. The public 1.0 and 1.1.1 banks use the same audio data.
