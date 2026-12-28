@echo off
rem nxcaa2014: builds the instrumented NRO (app\out\switch-pgo-gen, in-place copies, LTO) that records a fresh PGO profile.
rem Play it in real games (menus, kickoff, a few drives, crowd and replay views); it writes pgo\banjo_pgo_<N>.stream next
rem to the NRO every 2 minutes, at HOME and at exit. Then, on this PC:
rem   python tools\pgo_merge.py <folder with the streams> pgo-inplace      (move the old pgo-inplace\*.gcda aside first)
rem   tools\build_switch_release.bat or tools\build_switch.bat with BUILD_DIR=app\out\switch-pgo-use (BANJO_PGO=use)
rem Never run this while another build or an emulator run is going. JOBS=1 is the default here (the LTO step is large).
set "ROOT=%~dp0.."
if "%BUILD_DIR%"=="" set "BUILD_DIR=%ROOT%\app\out\switch-pgo-gen"
if "%JOBS%"=="" set "JOBS=1"
if "%IN_PLACE%"=="" set "IN_PLACE=ON"
set "CMAKE_EXTRA=-DBANJO_PGO=generate -DBANJO_SWITCH_LTO=ON -DBANJO_SWITCH_LTO_JOBS=4 -DBANJO_RENUT_RELEASE_SHADERS=ON %CMAKE_EXTRA%"
call "%~dp0build_switch.bat" %*
