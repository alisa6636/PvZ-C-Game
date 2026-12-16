@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
set SDL2_DIR=C:\SDL2\SDL2-2.32.10
set MIXER_DIR=C:\SDL2\SDL2_mixer-2.8.2
set INC_DIR=C:\SDL2\inc
cl /utf-8 /W3 /nologo tools\test_audio.c audio.c /I"%INC_DIR%" /I. /link "%SDL2_DIR%\lib\x64\SDL2.lib" "%MIXER_DIR%\lib\x64\SDL2_mixer.lib" /Fe:tools\test_audio.exe
if errorlevel 1 exit /b 1
copy /Y "%SDL2_DIR%\lib\x64\SDL2.dll" tools\ >nul
copy /Y "%MIXER_DIR%\lib\x64\SDL2_mixer.dll" tools\ >nul
tools\test_audio.exe

