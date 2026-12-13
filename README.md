# Rosu (osu-relife fork)

This repository is a fork of the old [osu-relife](https://github.com/hq-af/osu-relife) project originally created in 2018 by `hq.af`. It removes the Visual Studio dependency so the project builds with 32-bit MinGW GCC, fixes several bugs from the original codebase, and replaces the hardcoded private server dropdown with a custom server URL input.

## Disclaimer

This project is intended for educational and research purposes only, such as studying Win32 API hooking, DLL injection, and Image File Execution Options on Windows.

Neither the original creator nor the maintainers of this fork are responsible for any misuse of this software or any consequences that result from running it, including account restrictions, bans, system instability, or other damages. Use it at your own risk and comply with the terms of service of any game or service you interact with.

## Features

- Multiple profiles stored in `%LOCALAPPDATA%\relife_profiles.ini`
- Profile selector window shown on game launch
- Random profile generation (MAC address, serial number, uninstall ID)
- Custom private server URL input (leave blank for Bancho, or enter any host/URL to redirect `ppy.sh` and `*.ppy.sh` DNS lookups)
- Static 32-bit builds with no Visual C++ Redistributable or MinGW runtime DLLs required

## What changed in this fork

- Replaced the Visual Studio solution and `.vcxproj` files with a standalone [build.bat](build.bat) script using 32-bit GCC (`mingw-w64-i686-gcc`) and vendored MinHook C source.
- Removed MSVC-only ATL dependencies (`atlbase.h`, `atlconv.h`, `atlstr.h`) in favor of standard Win32 APIs.
- Replaced the hardcoded `*.osu-relife.ga` server dropdown with a text input and limited DNS redirection to `ppy.sh` domains.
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

This builds `Release\osu-relife.exe` and `Release\pill.dll`. To remove build artifacts, run:

```cmd
build.bat clean
```

## License

MIT License. See [LICENSE](LICENSE) for details. Original copyright (c) 2018 hq.af.
