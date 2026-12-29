@echo off
setlocal
cd /d "%~dp0"
call env.cmd || exit /b 1
cl %CXXFLAGS% /Fobuild\ /Febuild\com.exe tests\com.cpp /link %LDFLAGS% %LIBS% || exit /b 1
build\com.exe || exit /b 1
cl %CXXFLAGS% /Fobuild\ /Febuild\tiles.exe tests\tiles.cpp /link %LDFLAGS% %LIBS% || exit /b 1
build\tiles.exe || exit /b 1
cl %CXXFLAGS% /Fobuild\ /Febuild\offline.exe tests\offline.cpp build\factor.obj build\setup.res /link %LDFLAGS% %LIBS% shell32.lib || exit /b 1
build\offline.exe
exit /b %errorlevel%
