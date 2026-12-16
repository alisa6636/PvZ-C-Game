@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cl /utf-8 /W3 /nologo test_logic.c logic.c objects.c story.c /Fe:test_logic.exe >nul
if errorlevel 1 (
    echo [FAIL] compile error
    exit /b 1
)
test_logic.exe
