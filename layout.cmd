@echo off
setlocal
cd /d "%~dp0"
call env.cmd || exit /b 1
rc /nologo /d PINGATE_LAYOUT /fobuild\dialog.res src\phone.rc || exit /b 1
cl %CXXFLAGS% /Fobuild\ /Febuild\layout.exe tests\layout.cpp build\install.obj build\storage.obj build\factor.obj build\qrcodegen.obj build\dialog.res build\setup.res /link /SUBSYSTEM:CONSOLE /MANIFEST:EMBED /MANIFESTINPUT:src\app.manifest %LDFLAGS% %LIBS% shell32.lib comctl32.lib gdiplus.lib || exit /b 1
build\layout.exe
exit /b %errorlevel%
