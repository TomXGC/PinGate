@echo off
if defined VSCMD_VER if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" goto ready
set "VSROOT="
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
if not defined VSROOT exit /b 1
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
:ready
if not exist build mkdir build
if not exist release mkdir release
set "CXXFLAGS=/nologo /std:c++17 /permissive- /EHsc /utf-8 /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 /W4 /WX /O2 /MT /guard:cf /GS /sdl /Zc:__cplusplus /DWIN32 /DNDEBUG /Ithird_party /Isrc"
set "LDFLAGS=/INCREMENTAL:NO /guard:cf /DYNAMICBASE /NXCOMPAT /HIGHENTROPYVA /CETCOMPAT /DEPENDENTLOADFLAG:0x800 /OPT:REF /OPT:ICF"
set "LIBS=advapi32.lib user32.lib ole32.lib gdi32.lib bcrypt.lib crypt32.lib uuid.lib shlwapi.lib"
exit /b 0
