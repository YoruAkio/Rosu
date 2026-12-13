# Rosu (osu-relife fork)

This repository is a fork of the old [osu-relife](https://github.com/hq-af/osu-relife) project originally created in 2018 by `hq.af`. It removes the Visual Studio dependency so the project builds with 32-bit MinGW GCC, fixes several bugs from the original codebase, and replaces the hardcoded private server dropdown with a custom server URL input.

## Disclaimer

This project is intended for educational and research purposes only, such as studying Win32 API hooking, DLL injection, and Image File Execution Options on Windows.

Neither the original creator nor the maintainers of this fork are responsible for any misuse of this software or any consequences that result from running it, including account restrictions, bans, system instability, or other damages. Use it at your own risk and comply with the terms of service of any game or service you interact with.

## Features

- Multiple profiles stored in `%LOCALAPPDATA%\relife_profiles.ini`
- Profile selector window shown on game launch
- Random profile generation (MAC address, serial number, uninstall ID)
- Custom private server URL input in the portable launcher (leave blank for Bancho, or enter any server host to pass `-devserver <server>` to `osu!.exe`)
- Static 32-bit builds with no Visual C++ Redistributable or MinGW runtime DLLs required

## What changed in this fork

- Added a portable launcher (`osu-relife-portable.exe`) that opens the profile UI directly, stores config files in its own folder, and launches `osu!.exe` with `pill.dll` injected without admin rights or registry IFEO keys.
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

This builds three files in `Release\`:

- `Release\osu-relife-portable.exe` (portable launcher, no admin rights or registry changes; keep `pill.dll` in the same folder)
- `Release\osu-relife.exe` (IFEO debugger hook version)
- `Release\pill.dll` (injected hook library used by both)

To remove build artifacts, run:

```cmd
build.bat clean
```

## License

MIT License. See [LICENSE](LICENSE) for details. Original copyright (c) 2018 hq.af.
