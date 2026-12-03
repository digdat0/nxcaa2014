@echo off
rem Configures the host SDK build (the code generator, rexglue.exe) from this tree's sdk\ into sdk\out\host.
call "%~dp0pc_env.bat" || exit /b 1
cmake -S "%~dp0..\sdk" -B "%~dp0..\sdk\out\host" -G Ninja -DCMAKE_BUILD_TYPE=Release %REX_CMAKE_COMPILERS% -DREXGLUE_ENABLE_TRACY=OFF
