@echo off
REM ============================================================
REM  build.bat - Build the PvZ game (portable, no hardcoded paths)
REM
REM  Requirements:
REM    - Visual Studio 2022+ with "Desktop development with C++"
REM    - SDL2 + SDL2_image + SDL2_mixer + SDL2_ttf (VC x64 builds)
REM
REM  SDL2 location:
REM    - Set environment variable SDL2_ROOT to your SDL2 base folder
REM      (the folder that contains SDL2-*, SDL2_image-*, ... subfolders).
REM    - Default is C:\SDL2 if SDL2_ROOT is not set.
REM
REM  Usage:  build.bat          (build pvz_game.exe)
REM          build.bat test     (build + run pure-C logic tests, no SDL2)
REM ============================================================
setlocal

REM ---- decide mode ----
set "MODE=game"
if /i "%~1"=="test" set "MODE=test"

REM ============================================================
REM  Find Visual Studio via vswhere (works for any version/edition)
REM ============================================================
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo [build] ERROR: vswhere.exe not found.
    echo          Install Visual Studio 2022+ with "Desktop development with C++".
    exit /b 1
)

REM (write vswhere output to a temp file, then read first line; more reliable than for /f with spaced paths)
set "VS_PATH="
"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath > "%TEMP%\pvz_vspath.txt"
set /p VS_PATH=<"%TEMP%\pvz_vspath.txt"
del "%TEMP%\pvz_vspath.txt" >nul 2>&1
if not defined VS_PATH (
    echo [build] ERROR: Visual Studio with C++ tools not found.
    echo          Install "Desktop development with C++" workload.
    exit /b 1
)

call "%VS_PATH%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 (
    echo [build] ERROR: failed to initialize Visual Studio environment.
    exit /b 1
)

REM ============================================================
REM  MODE: test  (pure C logic tests, no SDL2 needed)
REM ============================================================
if "%MODE%"=="test" (
    echo [build] compiling logic tests - pure C, no SDL2 ...
    cl /nologo /utf-8 /W3 test_logic.c logic.c objects.c story.c /Fe:test_logic.exe
    if errorlevel 1 (
        echo [build] test compile FAILED
        exit /b 1
    )
    echo [build] running test_logic.exe ...
    test_logic.exe
    exit /b %errorlevel%
)

REM ============================================================
REM  MODE: game  (needs SDL2)
REM ============================================================
if not defined SDL2_ROOT set "SDL2_ROOT=C:\SDL2"
if not exist "%SDL2_ROOT%" (
    echo [build] ERROR: SDL2_ROOT "%SDL2_ROOT%" does not exist.
    echo          Install SDL2 and set SDL2_ROOT, or place SDL2 in C:\SDL2.
    echo          See README.md "SDL2 installation" section.
    exit /b 1
)

REM ---- auto-detect each SDL2 library folder by locating its .lib ----
set "SDL2_DIR="
set "MIXER_DIR="
set "TTF_DIR="
set "IMAGE_DIR="
for /f "delims=" %%f in ('dir /s /b /a-d "%SDL2_ROOT%\SDL2.lib" 2^>nul') do if not defined SDL2_DIR for %%d in ("%%~dpf..\..") do set "SDL2_DIR=%%~fd"
for /f "delims=" %%f in ('dir /s /b /a-d "%SDL2_ROOT%\SDL2_mixer.lib" 2^>nul') do if not defined MIXER_DIR for %%d in ("%%~dpf..\..") do set "MIXER_DIR=%%~fd"
for /f "delims=" %%f in ('dir /s /b /a-d "%SDL2_ROOT%\SDL2_ttf.lib" 2^>nul') do if not defined TTF_DIR for %%d in ("%%~dpf..\..") do set "TTF_DIR=%%~fd"
for /f "delims=" %%f in ('dir /s /b /a-d "%SDL2_ROOT%\SDL2_image.lib" 2^>nul') do if not defined IMAGE_DIR for %%d in ("%%~dpf..\..") do set "IMAGE_DIR=%%~fd"

if not defined SDL2_DIR (
    echo [build] ERROR: SDL2.lib not found under "%SDL2_ROOT%".
    echo          Set SDL2_ROOT to the folder containing the SDL2 VC builds.
    exit /b 1
)
if not defined MIXER_DIR (
    echo [build] ERROR: SDL2_mixer.lib not found under "%SDL2_ROOT%".
    exit /b 1
)
if not defined TTF_DIR (
    echo [build] ERROR: SDL2_ttf.lib not found under "%SDL2_ROOT%".
    exit /b 1
)
if not defined IMAGE_DIR (
    echo [build] ERROR: SDL2_image.lib not found under "%SDL2_ROOT%".
    exit /b 1
)

echo [build] SDL2 core  : %SDL2_DIR%
echo [build] SDL2_mixer : %MIXER_DIR%
echo [build] SDL2_ttf   : %TTF_DIR%
echo [build] SDL2_image : %IMAGE_DIR%

REM ---- consolidate all headers into build\sdl2_inc\SDL2 ----
REM (VC zips ship headers flat, but source uses <SDL2/...>)
set "INC_DIR=build\sdl2_inc"
if not exist "%INC_DIR%\SDL2" mkdir "%INC_DIR%\SDL2"
xcopy /Y /Q "%SDL2_DIR%\include\*" "%INC_DIR%\SDL2\" >nul
xcopy /Y /Q "%MIXER_DIR%\include\*" "%INC_DIR%\SDL2\" >nul
xcopy /Y /Q "%TTF_DIR%\include\*" "%INC_DIR%\SDL2\" >nul
xcopy /Y /Q "%IMAGE_DIR%\include\*" "%INC_DIR%\SDL2\" >nul

echo [build] compiling pvz_game.exe ...
cl /nologo /utf-8 /W3 /DUSE_TTF main.c logic.c objects.c story.c render.c audio.c /I"%INC_DIR%" /link "%SDL2_DIR%\lib\x64\SDL2.lib" "%MIXER_DIR%\lib\x64\SDL2_mixer.lib" "%TTF_DIR%\lib\x64\SDL2_ttf.lib" "%IMAGE_DIR%\lib\x64\SDL2_image.lib" /OUT:pvz_game.exe
if errorlevel 1 (
    echo [build] FAILED
    exit /b 1
)

REM ---- copy DLLs next to the exe so the game can run ----
copy /Y "%SDL2_DIR%\lib\x64\SDL2.dll" >nul
copy /Y "%MIXER_DIR%\lib\x64\SDL2_mixer.dll" >nul
copy /Y "%TTF_DIR%\lib\x64\SDL2_ttf.dll" >nul
copy /Y "%IMAGE_DIR%\lib\x64\SDL2_image.dll" >nul

echo [build] OK: pvz_game.exe  (DLLs copied next to exe)
echo [build] Run: pvz_game.exe
exit /b 0
