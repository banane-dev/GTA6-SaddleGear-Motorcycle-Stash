@echo off
setlocal
cd /d "%~dp0" || exit /b 1
set "DEV="
if not exist build mkdir build
if not exist build\test mkdir build\test
if not exist build\legacy mkdir build\legacy
for /f "tokens=*" %%I in ('"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath') do set "DEV=%%I"
if not defined DEV (
    echo Visual Studio C++ x64 Build Tools not found.
    exit /b 1
)
call "%DEV%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set "CXX=/nologo /std:c++20 /utf-8 /permissive- /W4 /WX /O2 /MT /EHsc /guard:cf /Isrc /Fobuild\"
python -B tools\catalogs.py || exit /b 1
rc.exe /nologo /fo build\version.res src\version.rc || exit /b 1
cl /nologo /O2 /MT /W3 /guard:cf /Fobuild\ /c vendor\minhook\src\buffer.c vendor\minhook\src\hook.c vendor\minhook\src\trampoline.c vendor\minhook\src\hde\hde64.c || exit /b 1
set "MH=build\buffer.obj build\hook.obj build\trampoline.obj build\hde64.obj"
lib /nologo /machine:x64 /def:src\vicehook.def /out:build\host_api.lib || exit /b 1
cl %CXX% /LD src\plugin.cpp build\host_api.lib build\version.res %MH% /link /OUT:build\SaddleGear.asi /INCREMENTAL:NO /DYNAMICBASE /NXCOMPAT /GUARD:CF /OPT:REF /OPT:ICF /Brepro || exit /b 1
if /I "%~1"=="compile" exit /b 0
cl %CXX% tests\test.cpp %MH% /Fe:build\tests.exe /link /INCREMENTAL:NO || exit /b 1
rem Both AutoStash modules are test doubles. They never enter dist.
cl %CXX% /LD tests\reservation.cpp /link /OUT:build\test\AutoStash.asi /IMPLIB:build\reservation.lib /INCREMENTAL:NO || exit /b 1
cl %CXX% /LD /DLEGACY tests\reservation.cpp /link /OUT:build\legacy\AutoStash.asi /IMPLIB:build\legacy.lib /INCREMENTAL:NO || exit /b 1
build\tests.exe || exit /b 1
cl %CXX% /LD tests\host.cpp /link /OUT:build\test\ViceHook.dll /IMPLIB:build\host.lib /INCREMENTAL:NO || exit /b 1
copy /Y build\SaddleGear.asi build\test\SaddleGear.asi >nul || exit /b 1
cl %CXX% tests\load.cpp /Fe:build\test\load.exe /link /INCREMENTAL:NO || exit /b 1
python -B tests\loader.py || exit /b 1
python -B tools\package.py || exit /b 1
exit /b 0
