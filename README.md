# Vercidium Audio (Native)

3D raytraced audio C++ GDExtension with realistic muffling, reverb, ambience and visualisation for Godot 4, using OpenAL Soft or FMOD Core as the audio backend.

> [!WARNING]
> This repository contains the source code for the plugin. For releases, see the [Releases page](https://github.com/vercidium-audio/vaudio-godot-native-3d/releases).

For Mono Godot (C#), please use [this plugin](https://github.com/vercidium-audio/vaudio-godot-mono-3d/releases).

This repository requires Vercidium Audio v1.12.0 and either OpenAL Soft or FMOD:
- Vercidium Audio SDK from [vercidium.com](https://vercidium.com)
- OpenAL Soft 1.25.2 from [github.com/kcat/openal-soft](https://github.com/kcat/openal-soft/releases/tag/1.25.2). Linux, Mac and ARM64 libraries are available in the latest [Releases](/releases)
- FMOD Engine 2.03.x from [fmod.com/download](https://www.fmod.com/download)

Windows (x64 and ARM64), Linux (x64 and ARM64) and macOS (universal: Apple Silicon and Intel) are supported. The Windows ARM64 build needs the ARM64 Visual C++ redistributable.

> Please note that the Vercidium Audio SDK is not free for commercial use. See [vercidium.com/eula](https://vercidium.com/eula)

## Features

- Muffle sounds in real time
- Accurate reverb in any environment
- Innovative event-based raytracing system
- Realistic energy-based model using materials
- Dynamic scene updates - automatically handles moving objects

## References
- [Vercidium Audio documentation](https://vercidium.com/docs)

## Using FMOD

To play sound through FMOD Core instead of OpenAL Soft:

1. Set `backend` to `FMOD` in `Project > Project Settings > General > Audio > Vaudio`
2. Restart Godot, as the backend is only chosen when Godot starts
3. Copy the FMOD Core library from an FMOD Engine 2.03.x install ([fmod.com/download](https://www.fmod.com/download)) into your project folder, beside `project.godot`:

| Platform | File in the FMOD Engine |
|---|---|
| Windows x64 | `api/core/lib/x64/fmod.dll` |
| Windows ARM64 | `api/core/lib/arm64/fmod.dll` |
| Linux x64 | `api/core/lib/x86_64/libfmod.so` |
| Linux ARM64 | `api/core/lib/arm64/libfmod.so` |
| macOS (universal) | `api/core/lib/libfmod.dylib` |

Currently only FMOD 2.03.x is supported. Instead of copying the library, you can set `audio/vaudio/fmod_library_path` to it, or to the FMOD Engine's `api/core/lib` folder (the subfolder matching the current architecture is used). On Linux, `libfmod.so` is a symlink, so copy the real file with `cp -L`. On macOS, remove the quarantine flag from a downloaded library first: `xattr -d com.apple.quarantine libfmod.dylib`.

When you export, the plugin copies the library for the export's platform and architecture beside the exported game, or prints a warning if it can't find one. See [Using FMOD](https://vercidium.com/docs/godot/getting-started#using-fmod) for details.

## Building

On Windows, run `build.bat` (builds x86_64 and arm64). On Linux/macOS, run `build-unix.sh` (auto-detects the host - Linux builds an x86_64 or arm64 `.so` for the host, macOS builds a universal `.dylib`).

The build expects the Vercidium Audio SDK in `thirdparty/vaudio/lib/{folder}` and OpenAL Soft in `thirdparty/openal/lib/{folder}`, where `{folder}` is the SDK's platform folder name (`windows`, `windows-arm64`, `linux`, `linux-arm64` or `mac`). The output goes into `addons/vaudio-godot-native-2d/bin/{folder}`, along with copies of `vaudionative` and OpenAL Soft. To use the dev SDK's debug window, also copy the files from the SDK's `2d/debug-window/{folder}` folder into `thirdparty/vaudio/lib/{folder}`, and the build copies them into `bin/{folder}` too.

The FMOD headers are in `common/backend/fmod/inc`. FMOD isn't needed to build, as the plugin loads the FMOD library at runtime.

To automatically copy the plugin to your game, add your game's path to `.env`, e.g. `VAUDIO_RELEASE_DIR=your-godot-game\addons\vaudio-godot-native-2d`

## Licencing

The Vercidium Audio SDK is free for non-commercial products only. To purchase a licence for commercial use, head over to the [Vercidium Audio website](https://vercidium.com).

This plugin uses OpenAL Soft, which is licensed under LGPL v2.1. Source is available at https://github.com/kcat/openal-soft.

FMOD is made by Firelight Technologies and isn't included in this plugin. Shipping a game that uses FMOD requires accepting the FMOD EULA and/or an FMOD licence. See [fmod.com/licensing](https://www.fmod.com/licensing).
