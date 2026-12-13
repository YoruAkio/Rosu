# Rosu (osu-relife fork)

This repository is a fork of the old [osu-relife](https://github.com/hq-af/osu-relife) project originally created in 2018 by `hq.af`. It replaces Visual Studio with a 32-bit MinGW GCC build script, fixes several bugs from the original codebase, and adds two new editions: a portable launcher (`osu-relife-portable.exe`) and a hook-free standalone machine ID utility (`osu-relife-standalone.exe`).

## Disclaimer

This project is intended for educational and research purposes only, such as studying Win32 API hooking, DLL injection, and Image File Execution Options on Windows.

Neither the original creator nor the maintainers of this fork are responsible for any misuse of this software or any consequences that result from running it, including account restrictions, bans, system instability, or other damages. Use it at your own risk and comply with the terms of service of any game or service you interact with.

## Features

- Three editions to pick from: portable launcher (`osu-relife-portable.exe`), standalone hook-free utility (`osu-relife-standalone.exe`), and IFEO debugger hook (`osu-relife.exe`)
- Multiple profiles in the portable and IFEO editions (stored next to the executable in portable mode, or in `%LOCALAPPDATA%\relife_profiles.ini` in IFEO mode)
- Random identifier generation (MAC address, serial number, uninstall ID)
- Custom private server URL input in the portable launcher (leave blank for Bancho, or enter any server host to pass `-devserver <server>` to `osu!.exe`)
- Standalone edition with automatic backup and one-click restore (`relife_standalone_backup.ini`) for network adapter MAC, osu! `UninstallID`, and Windows `MachineGuid`
- Static 32-bit builds with no Visual C++ Redistributable or MinGW runtime DLLs required

## How to use

Download the latest release from [GitHub Releases](https://github.com/YoruAkio/Rosu/releases) (latest: [V0.7.1](https://github.com/YoruAkio/Rosu/releases/tag/V0.7.1)).

### Option 1: Portable launcher (recommended)

No administrator rights or registry changes needed.

1. Download `Rosu-V0.7.1-portable.zip` and extract it to any folder. Keep `osu-relife-portable.exe` and `pill.dll` in the same folder.
2. Run `osu-relife-portable.exe`.
3. Pick an existing profile from the dropdown, or click `+` to create a new one (`x` deletes the current profile, `Random` generates new MAC/HWID/UninstallID values).
4. Optional: enter a private server host in `Server URL` (for example `ripple.moe` or `akatsuki.pw`). Leave it blank to play on Bancho. When set, the launcher starts osu! with `-devserver <server>`.
5. Check the `osu!.exe` path. It auto-detects `osu!.exe` from the current folder, Windows Registry associations, and common install folders (`%LOCALAPPDATA%\osu!\osu!.exe`, `C:\osu!\osu!.exe`, Program Files). If your game is somewhere else, click `...` to browse for it.
6. Click `Launch osu!`. Your profiles are saved to `relife_profiles.ini` and the osu! path is saved to `relife_portable.ini` in the same folder.

### Option 2: Standalone version (no hooks / no DLL injection)

Modifies machine identifiers directly in the Windows Registry instead of injecting `pill.dll` into `osu!.exe`. No profiles or server URL; requires administrator privileges.

1. Download `Rosu-V0.7.1-standalone.zip` (or `osu-relife-standalone.exe`) and run `osu-relife-standalone.exe`. Accept the UAC prompt (administrator rights are required).
2. Select your physical network adapter from the `Adapter` dropdown.
3. Click `Randomize` (or edit the `MAC`, `UninstallID`, and `MachineGuid` fields manually). Generated MAC addresses use the locally administered unicast bit so Wi-Fi and Ethernet drivers accept them.
4. Click `Apply Changes`. The tool automatically backs up your original values to `relife_standalone_backup.ini` next to the executable, writes the updated registry values, and briefly restarts the selected network adapter.
5. Click `Restore Original` at any time to revert to the values saved in `relife_standalone_backup.ini`.

Note: Because this edition uses no hooks or kernel drivers, it changes the network adapter MAC address, `HKCU\Software\osu!\UninstallID`, and `HKLM\SOFTWARE\Microsoft\Cryptography\MachineGuid`, not physical disk firmware serial numbers.

### Option 3: IFEO version (intercepts normal osu! launches)

This version registers an Image File Execution Options debugger key for `osu!.exe` in the Windows registry and requires administrator privileges.

1. Download `Rosu-V0.7.1-ifeo.zip` and extract it to a permanent folder. Keep `osu-relife.exe` and `pill.dll` together.
2. Run `osu-relife.exe` once and accept the UAC prompt to enable the hook.
3. Launch `osu!.exe` normally (or with `-devserver <server>` in your shortcut). The profile selector window will appear before the game starts; click `Load/Save` to continue into osu!.
4. To disable or uninstall the hook, run `osu-relife.exe` again (or run `osu-relife.exe /uninstall` as administrator).

## What changed in this fork

- Added a standalone edition (`osu-relife-standalone.exe`) that edits network adapter MAC, `HKCU\Software\osu!\UninstallID`, and Windows `MachineGuid` directly in the registry without DLL injection or hooks, with automatic backup and restore.
- Added a portable launcher (`osu-relife-portable.exe`) that opens the profile UI directly, auto-detects `osu!.exe`, stores config files in its own folder, and launches `osu!.exe` with `pill.dll` injected without admin rights or registry IFEO keys.
- Replaced the Visual Studio solution and `.vcxproj` files with a standalone [build.bat](build.bat) script using 32-bit GCC (`mingw-w64-i686-gcc`) and vendored MinHook C source.
- Removed MSVC-only ATL dependencies (`atlbase.h`, `atlconv.h`, `atlstr.h`) in favor of standard Win32 APIs.
- Removed the legacy DNS (`GetAddrInfoW`) and TLS certificate hooks from `pill.dll`; private servers now use osu!'s native `-devserver <server>` launch flag via `osu-relife-portable.exe` (or standard command-line arguments).
- Moved UI and hook setup out of `DllMain` into a worker thread synchronized with a named event to avoid Windows loader lock deadlocks.
- Fixed memory leaks, buffer size bugs, and stack-pointer lifetime issues in `Utils.cpp`, `factory.cpp`, `ui.cpp`, and `hooks.cpp`.

## Building from source

Install 32-bit MinGW GCC through [MSYS2](https://www.msys2.org/):

```bash
pacman -S mingw-w64-i686-gcc
```

Then run the build script from the repository root:

```cmd
build.bat
```

This builds four files in `Release\`:

- `Release\osu-relife-portable.exe` (portable launcher, no admin rights or registry changes; keep `pill.dll` in the same folder)
- `Release\osu-relife-standalone.exe` (standalone machine ID utility, no `pill.dll` or hooks; requires admin)
- `Release\osu-relife.exe` (IFEO debugger hook version)
- `Release\pill.dll` (injected hook library used by the portable and IFEO versions)

To remove build artifacts, run:

```cmd
build.bat clean
```

## License

MIT License. See [LICENSE](LICENSE) for details. Original copyright (c) 2018 hq.af.
