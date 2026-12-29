@echo off
setlocal
cd /d "%~dp0"
call env.cmd || exit /b 1
cl %CXXFLAGS% /Fobuild\ /Febuild\session.exe tests\session.cpp /link %LDFLAGS% %LIBS% || exit /b 1
build\session.exe || exit /b 1
cl /nologo /O2 /MT /guard:cf /DNDEBUG /c third_party\qrcodegen.c /Fobuild\qrcodegen.obj || exit /b 1
cl %CXXFLAGS% /Fobuild\ /Febuild\core.exe src\factor.cpp src\storage.cpp tests\core.cpp build\qrcodegen.obj /link %LDFLAGS% %LIBS% || exit /b 1
build\core.exe
exit /b %errorlevel%
