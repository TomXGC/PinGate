@echo off
setlocal
cd /d "%~dp0"
call env.cmd || exit /b 1
rc /nologo /fobuild\phone.res src\phone.rc || exit /b 1
cl %CXXFLAGS% /MP /Fobuild\ /LD /Febuild\PinGate.dll src\factor.cpp src\storage.cpp src\provider.cpp src\phone.cpp build\phone.res /link /DEF:src\provider.def %LDFLAGS% %LIBS% || exit /b 1
if /i "%~1"=="dll" exit /b 0
if not exist build\pingate.ico powershell.exe -NoProfile -File src\icon.ps1
if not exist build\pingate.ico exit /b 1
cl /nologo /O2 /MT /guard:cf /DNDEBUG /c third_party\qrcodegen.c /Fobuild\qrcodegen.obj || exit /b 1
rc /nologo /fobuild\setup.res src\setup.rc || exit /b 1
cl %CXXFLAGS% /MP /Fobuild\ /Ferelease\PinGate.exe src\setup.cpp src\install.cpp build\factor.obj build\storage.obj build\qrcodegen.obj build\setup.res /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:src\app.manifest %LDFLAGS% %LIBS% shell32.lib comctl32.lib || exit /b 1
exit /b 0
