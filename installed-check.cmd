@echo off
setlocal
cd /d "%~dp0"
call env.cmd || exit /b 1
cl %CXXFLAGS% /Fobuild\installed.obj /Febuild\installed.exe tests\installed.cpp /link %LDFLAGS% %LIBS% || exit /b 1
build\installed.exe
exit /b %errorlevel%
