@echo off
setlocal
cd /d "%~dp0"
call env.cmd || exit /b 1
call analyze.cmd || exit /b 1
call build.cmd || exit /b 1
call test.cmd || exit /b 1
call integration.cmd || exit /b 1
call layout.cmd || exit /b 1
call probe.cmd || exit /b 1
if exist build\reader\zxingcpp*.pyd python tests\read_qr.py || exit /b 1
echo All requested offline checks passed.
exit /b 0
