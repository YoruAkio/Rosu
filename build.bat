@echo off
setlocal enabledelayedexpansion

REM ============================================================================
REM Rosu GCC 32-bit (x86) Build Script
REM Requires MSYS2 mingw32 (i686-w64-mingw32) GCC toolchain
REM ============================================================================

set "ROOT=%~dp0"
set "OUT_DIR=%ROOT%Release"
set "OBJ_DIR=%ROOT%build\obj"

REM Locate 32-bit GCC toolchain (prefer MINGW32_BIN env, MSYS2 mingw32, or PATH)
if not defined MINGW32_BIN set "MINGW32_BIN=C:\msys64\mingw32\bin"
if exist "%MINGW32_BIN%\g++.exe" (
    set "PATH=%MINGW32_BIN%;%PATH%"
    set "CC=%MINGW32_BIN%\gcc.exe"
    set "CXX=%MINGW32_BIN%\g++.exe"
    set "WINDRES=%MINGW32_BIN%\windres.exe"
) else (
    where i686-w64-mingw32-g++ >nul 2>&1
    if !errorlevel! equ 0 (
        set "CC=i686-w64-mingw32-gcc"
        set "CXX=i686-w64-mingw32-g++"
        where i686-w64-mingw32-windres >nul 2>&1
        if !errorlevel! equ 0 (
            set "WINDRES=i686-w64-mingw32-windres"
        ) else (
            set "WINDRES=windres"
        )
    ) else (
        echo [ERROR] 32-bit MinGW GCC not found!
        echo Install it via MSYS2: pacman -S mingw-w64-i686-gcc
        exit /b 1
    )
)

if /i "%~1"=="clean" (
    echo Cleaning build artifacts...
    if exist "%ROOT%build" rmdir /s /q "%ROOT%build"
    if exist "%OUT_DIR%\osu-relife.exe" del /q "%OUT_DIR%\osu-relife.exe"
    if exist "%OUT_DIR%\osu-relife-portable.exe" del /q "%OUT_DIR%\osu-relife-portable.exe"
    if exist "%OUT_DIR%\osu-relife-standalone.exe" del /q "%OUT_DIR%\osu-relife-standalone.exe"
    if exist "%OUT_DIR%\pill.dll" del /q "%OUT_DIR%\pill.dll"
    echo Done.
    exit /b 0
)

if not exist "%OUT_DIR%" mkdir "%OUT_DIR%"
if not exist "%OBJ_DIR%\minhook" mkdir "%OBJ_DIR%\minhook"
if not exist "%OBJ_DIR%\pill" mkdir "%OBJ_DIR%\pill"
if not exist "%OBJ_DIR%\launcher" mkdir "%OBJ_DIR%\launcher"
if not exist "%OBJ_DIR%\portable" mkdir "%OBJ_DIR%\portable"
if not exist "%OBJ_DIR%\standalone" mkdir "%OBJ_DIR%\standalone"

set "INCLUDES=-I"%ROOT%src" -I"%ROOT%vendor\minhook\include""
set "CFLAGS=-m32 -O2 -Wall -DNDEBUG %INCLUDES%"
set "CXXFLAGS=-m32 -std=c++17 -O2 -Wall -DNDEBUG %INCLUDES%"
set "STATIC_FLAGS=-static -static-libgcc -static-libstdc++"

echo [1/6] Building MinHook (x86)...
"%CC%" %CFLAGS% -c "%ROOT%vendor\minhook\src\buffer.c"     -o "%OBJ_DIR%\minhook\buffer.o"     || goto :fail
"%CC%" %CFLAGS% -c "%ROOT%vendor\minhook\src\hook.c"       -o "%OBJ_DIR%\minhook\hook.o"       || goto :fail
"%CC%" %CFLAGS% -c "%ROOT%vendor\minhook\src\trampoline.c" -o "%OBJ_DIR%\minhook\trampoline.o" || goto :fail
"%CC%" %CFLAGS% -c "%ROOT%vendor\minhook\src\hde\hde32.c"  -o "%OBJ_DIR%\minhook\hde32.o"      || goto :fail

echo [2/6] Building pill.dll (x86)...
set "PILL_DEFS=-DWIN32 -DUNICODE -D_UNICODE -DPILL_EXPORTS -D_WINDOWS -D_USRDLL"
"%CXX%" %CXXFLAGS% %PILL_DEFS% -c "%ROOT%src\pill\dllmain.cpp" -o "%OBJ_DIR%\pill\dllmain.o" || goto :fail
"%CXX%" %CXXFLAGS% %PILL_DEFS% -c "%ROOT%src\pill\factory.cpp" -o "%OBJ_DIR%\pill\factory.o" || goto :fail
"%CXX%" %CXXFLAGS% %PILL_DEFS% -c "%ROOT%src\pill\hooks.cpp"   -o "%OBJ_DIR%\pill\hooks.o"   || goto :fail
"%CXX%" %CXXFLAGS% %PILL_DEFS% -c "%ROOT%src\pill\ui.cpp"      -o "%OBJ_DIR%\pill\ui.o"      || goto :fail

"%CXX%" -m32 -shared -O2 %STATIC_FLAGS% ^
    "%OBJ_DIR%\pill\dllmain.o" ^
    "%OBJ_DIR%\pill\factory.o" ^
    "%OBJ_DIR%\pill\hooks.o" ^
    "%OBJ_DIR%\pill\ui.o" ^
    "%OBJ_DIR%\minhook\buffer.o" ^
    "%OBJ_DIR%\minhook\hook.o" ^
    "%OBJ_DIR%\minhook\trampoline.o" ^
    "%OBJ_DIR%\minhook\hde32.o" ^
    -o "%OUT_DIR%\pill.dll" ^
    -lole32 -loleaut32 -lshlwapi -lcomctl32 -lgdi32 -luser32 -ladvapi32 -liphlpapi || goto :fail

echo [3/6] Compiling launcher resources...
"%WINDRES%" -F pe-i386 -I "%ROOT%src" -I "%ROOT%src\launcher" "%ROOT%src\launcher\launcher.rc" -o "%OBJ_DIR%\launcher\launcher.res.o" || goto :fail

echo [4/6] Building osu-relife.exe (x86)...
set "EXE_DEFS=-DWIN32"
"%CXX%" %CXXFLAGS% %EXE_DEFS% -c "%ROOT%src\launcher\main.cpp"    -o "%OBJ_DIR%\launcher\main.o"    || goto :fail
"%CXX%" %CXXFLAGS% %EXE_DEFS% -c "%ROOT%src\launcher\modes.cpp"   -o "%OBJ_DIR%\launcher\modes.o"   || goto :fail
"%CXX%" %CXXFLAGS% %EXE_DEFS% -c "%ROOT%src\launcher\raymond.cpp" -o "%OBJ_DIR%\launcher\raymond.o" || goto :fail
"%CXX%" %CXXFLAGS% %EXE_DEFS% -c "%ROOT%src\launcher\utils.cpp"   -o "%OBJ_DIR%\launcher\utils.o"   || goto :fail

"%CXX%" -m32 -mwindows -O2 %STATIC_FLAGS% ^
    "%OBJ_DIR%\launcher\main.o" ^
    "%OBJ_DIR%\launcher\modes.o" ^
    "%OBJ_DIR%\launcher\raymond.o" ^
    "%OBJ_DIR%\launcher\utils.o" ^
    "%OBJ_DIR%\launcher\launcher.res.o" ^
    -o "%OUT_DIR%\osu-relife.exe" ^
    -lole32 -loleaut32 -lshell32 -luuid -ladvapi32 -luser32 || goto :fail

echo [5/6] Building osu-relife-portable.exe (x86)...
set "PORTABLE_DEFS=-DWIN32 -DUNICODE -D_UNICODE"
"%WINDRES%" -F pe-i386 -I "%ROOT%src" -I "%ROOT%src\portable" "%ROOT%src\portable\portable.rc" -o "%OBJ_DIR%\portable\portable.res.o" || goto :fail
"%CXX%" %CXXFLAGS% %PORTABLE_DEFS% -c "%ROOT%src\portable\main.cpp" -o "%OBJ_DIR%\portable\main.o" || goto :fail

"%CXX%" -m32 -mwindows -municode -O2 %STATIC_FLAGS% ^
    "%OBJ_DIR%\portable\main.o" ^
    "%OBJ_DIR%\portable\portable.res.o" ^
    -o "%OUT_DIR%\osu-relife-portable.exe" ^
    -lcomdlg32 -lcomctl32 -lole32 -lshell32 -ladvapi32 -lgdi32 -luser32 || goto :fail

echo [6/6] Building osu-relife-standalone.exe (x86)...
set "STANDALONE_DEFS=-DWIN32 -DUNICODE -D_UNICODE"
"%WINDRES%" -F pe-i386 -I "%ROOT%src" -I "%ROOT%src\standalone" "%ROOT%src\standalone\standalone.rc" -o "%OBJ_DIR%\standalone\standalone.res.o" || goto :fail
"%CXX%" %CXXFLAGS% %STANDALONE_DEFS% -c "%ROOT%src\standalone\main.cpp" -o "%OBJ_DIR%\standalone\main.o" || goto :fail

"%CXX%" -m32 -mwindows -municode -O2 %STATIC_FLAGS% ^
    "%OBJ_DIR%\standalone\main.o" ^
    "%OBJ_DIR%\standalone\standalone.res.o" ^
    -o "%OUT_DIR%\osu-relife-standalone.exe" ^
    -lsetupapi -luuid -liphlpapi -lole32 -ladvapi32 -lcomctl32 -lgdi32 -luser32 || goto :fail

echo.
echo [SUCCESS] Build complete:
echo   %OUT_DIR%\pill.dll
echo   %OUT_DIR%\osu-relife.exe
echo   %OUT_DIR%\osu-relife-portable.exe
echo   %OUT_DIR%\osu-relife-standalone.exe
exit /b 0

:fail
echo.
echo [FAILED] Build exited with errors.
exit /b 1
