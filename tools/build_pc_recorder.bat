@echo off
setlocal
call "%~dp0pc_env.bat" || exit /b 1
set "ROOT=%~dp0.."
set "BUILD_DIR=%ROOT%\app\out\pc_census"
if "%JOBS%"=="" set "JOBS=5"
cmake -S "%ROOT%\app" -B "%BUILD_DIR%" -G Ninja -DCMAKE_BUILD_TYPE=Release %REX_CMAKE_COMPILERS% -DREXGLUE_ENABLE_TRACY=OFF -DREXGLUE_USE_D3D12=ON -DREXGLUE_USE_VULKAN=ON "-DREXSDK_DIR=%ROOT%\sdk" -DBANJO_RENUT_RENDERER=ON -DRENUT_MISS_CENSUS=ON -DSASRT_HOT_IN_PLACE=OFF -DSASRT_HOT_GUARD_FORMS=OFF || exit /b 1
if /i "%1"=="configure" exit /b 0
rem Keep optional Switch trace calls out of the native copy generator.
python -B "%~dp0job_trace.py" --remove || exit /b 1
rem A fresh build may regenerate the guest files. Patch only after that target finishes.
cmake --build "%BUILD_DIR%" --target renut_codegen -j %JOBS% || exit /b 1
python -B "%~dp0recorder_pools.py" || exit /b 1
cmake --build "%BUILD_DIR%" -j %JOBS%
set "RESULT=%ERRORLEVEL%"
python -B "%~dp0recorder_pools.py" --remove || exit /b 1
exit /b %RESULT%
