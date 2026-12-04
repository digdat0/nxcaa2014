@echo off
rem Sets up the Windows host toolchain for building ReXGlue projects:
rem   - MSVC 14.5x headers/libs + Windows SDK (VS 18 Build Tools, vcvars64)
rem   - CMake 4.x and Ninja 1.13 (never the MSYS2 cmake: it mangles Windows paths)
rem   - LLVM clang 22 or later driving the MSVC ABI (-target x86_64-pc-windows-msvc), linked with lld-link
rem Usage: call tools\pc_env.bat, then run cmake with %REX_CMAKE_COMPILERS%.
rem NCAA 2014-nx: this machine's paths. Each can be set in the environment beforehand.
if "%VSROOT%"=="" set "VSROOT=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools"
if "%CMAKE_DIR%"=="" set "CMAKE_DIR=C:\Program Files\CMake\bin"
if "%NINJA_DIR%"=="" set "NINJA_DIR=%LOCALAPPDATA%\Microsoft\WinGet\Packages\Ninja-build.Ninja_Microsoft.Winget.Source_8wekyb3d8bbwe"
if "%PYTHON_DIR%"=="" set "PYTHON_DIR=%LOCALAPPDATA%\Programs\Python\Python315"
if "%LLVM_BIN%"=="" set "LLVM_BIN=C:/Program Files/LLVM/bin"
set "PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%"
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set "PATH=%PYTHON_DIR%;%CMAKE_DIR%;%NINJA_DIR%;%PATH%"
rem NCAA 2014-nx: Git for Windows ahead of an msys2 git on the PATH: the build stamp's git status (cmake\build_stamp.cmake,
rem run on every build) took 11.6 s with the msys2 one and 2.6 s with this one on this tree.
if exist "%ProgramFiles%\Git\cmd\git.exe" set "PATH=%ProgramFiles%\Git\cmd;%PATH%"
set "PYTHON_FWD=%PYTHON_DIR:\=/%/python.exe"
set REX_CMAKE_COMPILERS="-DCMAKE_C_COMPILER=%LLVM_BIN%/clang.exe" "-DCMAKE_CXX_COMPILER=%LLVM_BIN%/clang++.exe" -DCMAKE_C_COMPILER_TARGET=x86_64-pc-windows-msvc -DCMAKE_CXX_COMPILER_TARGET=x86_64-pc-windows-msvc -DCMAKE_LINKER_TYPE=LLD "-DCMAKE_RC_COMPILER=%LLVM_BIN%/llvm-rc.exe" "-DCMAKE_AR=%LLVM_BIN%/llvm-ar.exe" "-DCMAKE_C_FLAGS=-march=x86-64-v2" "-DCMAKE_CXX_FLAGS=-march=x86-64-v2" "-DPYTHON_EXECUTABLE=%PYTHON_FWD%" "-DPython3_EXECUTABLE=%PYTHON_FWD%"
rem The code generator writes the loaded game image here (tools\post_codegen.py: ro_constants.py and the entry modes
rem of flush_mode_flow.py read it). Game data: never committed or distributed.
set "REXGLUE_DUMP_IMAGE=%~dp0..\out\renut_image.bin"
