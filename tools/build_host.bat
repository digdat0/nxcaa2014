@echo off
rem Builds a target of the host SDK (default: rexglue, the code generator -> sdk\out\win-amd64\rexglue.exe),
rem configuring the folder first if needed.  Usage: tools\build_host.bat [target]
if not exist "%~dp0..\sdk\out\host\CMakeCache.txt" call "%~dp0cfg_host.bat" || exit /b 1
call "%~dp0pc_env.bat" || exit /b 1
set "TARGET=%~1"
if "%TARGET%"=="" set "TARGET=rexglue"
if "%JOBS%"=="" set "JOBS=14"
cmake --build "%~dp0..\sdk\out\host" --target %TARGET% -j %JOBS%
