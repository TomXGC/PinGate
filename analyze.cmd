@echo off
setlocal
cd /d "%~dp0"
call env.cmd || exit /b 1
if not exist build\analysis mkdir build\analysis
cl %CXXFLAGS% /analyze:only /analyze:external- /external:anglebrackets /external:W0 /c /Fobuild\analysis\ src\provider.cpp src\phone.cpp src\factor.cpp src\storage.cpp src\setup.cpp src\install.cpp
exit /b %errorlevel%
