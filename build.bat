@echo off
setlocal enabledelayedexpansion
cd /d "%~dp0"

set "VSPATH="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -property installationPath`) do set "VSPATH=%%i"
)
if not defined VSPATH if exist "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools" set "VSPATH=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools"
if not defined VSPATH if exist "C:\Program Files\Microsoft Visual Studio\2022\Community" set "VSPATH=C:\Program Files\Microsoft Visual Studio\2022\Community"

if not exist "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" (
    echo [-] Could not find Visual Studio Build Tools / vcvars64.bat.
    echo     Install "Desktop development with C++" and try again.
    exit /b 1
)

call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 (
    echo [-] vcvars64 failed.
    exit /b 1
)

if not exist build mkdir build

echo [*] Compiling resources...
rc /nologo /fo build\vortex.res res\vortex.rc
if errorlevel 1 (
    echo [-] Resource compile failed.
    exit /b 1
)

echo [*] Compiling Vortex...
cl /nologo /std:c++17 /EHsc /O2 /MT /W3 /utf-8 /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 ^
   src\util.cpp src\config.cpp src\render.cpp src\scanner.cpp ^
   src\covers.cpp src\ui.cpp src\main.cpp build\vortex.res ^
   /Fe:build\Vortex.exe /Fo:build\ ^
   /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED ^
   d2d1.lib dwrite.lib windowscodecs.lib winhttp.lib shell32.lib ole32.lib uuid.lib ^
   dwmapi.lib advapi32.lib user32.lib gdi32.lib

if errorlevel 1 (
    echo [-] Build failed.
    exit /b 1
)
echo [+] Done: build\Vortex.exe

echo [*] Compiling installer...
rc /nologo /fo build\installer.res res\installer.rc
if errorlevel 1 (
    echo [-] Installer resource compile failed.
    exit /b 1
)

cl /nologo /std:c++17 /EHsc /O2 /MT /W3 /utf-8 /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 ^
   src\setup.cpp build\installer.res ^
   /Fe:build\VortexSetup.exe /Fo:build\setup.obj ^
   /link /SUBSYSTEM:WINDOWS /MANIFEST:NO ^
   shell32.lib ole32.lib uuid.lib advapi32.lib user32.lib gdi32.lib

if errorlevel 1 (
    echo [-] Installer build failed.
    exit /b 1
)
echo [+] Done: build\VortexSetup.exe

