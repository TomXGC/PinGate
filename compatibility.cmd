@echo off
setlocal
cd /d "%~dp0"
if not exist build\previous\PinGate.dll exit /b 2
call env.cmd || exit /b 1
set "CXXFLAGS=%CXXFLAGS% /DPG_COMPAT"
if not exist build\analysis mkdir build\analysis
if not exist build\pingate.ico powershell.exe -NoProfile -File src\icon.ps1
if not exist build\pingate.ico exit /b 1
cl /nologo /O2 /MT /guard:cf /DNDEBUG /c third_party\qrcodegen.c /Fobuild\qrcodegen.obj || exit /b 1
rc /nologo /d PG_COMPAT /fobuild\phone.res src\phone.rc || exit /b 1
cl %CXXFLAGS% /MP /Fobuild\ /LD /Febuild\PinGate.dll src\factor.cpp src\storage.cpp src\provider.cpp src\phone.cpp build\phone.res /link /DEF:src\provider.def %LDFLAGS% %LIBS% || exit /b 1
rc /nologo /d PG_COMPAT /fobuild\setup.res src\setup.rc || exit /b 1
cl %CXXFLAGS% /MP /Fobuild\ /Ferelease\PinGate.exe src\setup.cpp src\install.cpp build\factor.obj build\storage.obj build\qrcodegen.obj build\setup.res /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:src\app.manifest %LDFLAGS% %LIBS% shell32.lib comctl32.lib || exit /b 1
cl %CXXFLAGS% /analyze:only /analyze:external- /external:anglebrackets /external:W0 /c /Fobuild\analysis\ src\provider.cpp src\phone.cpp src\install.cpp src\setup.cpp src\storage.cpp src\factor.cpp || exit /b 1
set "CXXFLAGS=%CXXFLAGS% /DPG_TEST"
cl %CXXFLAGS% /Fobuild\ /Febuild\com.exe tests\com.cpp /link %LDFLAGS% %LIBS% || exit /b 1
build\com.exe || exit /b 1
cl %CXXFLAGS% /Fobuild\ /Febuild\tiles.exe tests\tiles.cpp /link %LDFLAGS% %LIBS% || exit /b 1
build\tiles.exe || exit /b 1
cl %CXXFLAGS% /Fobuild\ /Febuild\offline.exe tests\offline.cpp build\factor.obj build\setup.res /link %LDFLAGS% %LIBS% shell32.lib || exit /b 1
build\offline.exe || exit /b 1
call test.cmd || exit /b 1
call layout.cmd || exit /b 1
exit /b 0
