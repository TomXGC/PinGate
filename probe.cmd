@echo off
setlocal
cd /d "%~dp0"
call env.cmd || exit /b 1
cl %CXXFLAGS% /Fobuild\probe.obj /Febuild\probe.exe tests\probe.cpp /link %LDFLAGS% %LIBS% || exit /b 1
build\probe.exe
exit /b %errorlevel%
