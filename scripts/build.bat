@echo off
rem Configures and builds OCF Engine on Windows (build.sh is the Linux version)
setlocal EnableExtensions DisableDelayedExpansion

set "BUILD_TYPE=Debug"
set "BUILD_DIR="
set "CLEAN="
set "RUN_TESTS="
set "CMAKE_ARGS="
set "ALL_ARGS=%*"

:parse
if "%~1"=="" goto run
if /i "%~1"=="debug" set "BUILD_TYPE=Debug" & goto next
if /i "%~1"=="release" set "BUILD_TYPE=Release" & goto next
if /i "%~1"=="-o" goto output
if /i "%~1"=="--output" goto output
if /i "%~1"=="-c" set "CLEAN=1" & goto next
if /i "%~1"=="--clean" set "CLEAN=1" & goto next
if /i "%~1"=="-t" set "RUN_TESTS=1" & goto next
if /i "%~1"=="--test" set "RUN_TESTS=1" & goto next
if /i "%~1"=="-h" goto help
if /i "%~1"=="--help" goto help
if "%~1"=="--" goto cmake_args
echo error: unknown argument: %~1 1>&2
call :usage 1>&2
exit /b 1

:next
shift /1
goto parse

:output
set "OUTPUT_ARG=%~2"
if not defined OUTPUT_ARG goto output_missing
if "%OUTPUT_ARG:~0,1%"=="-" goto output_missing
set "BUILD_DIR=%~f2"
rem A trailing backslash would escape the closing quote in "%BUILD_DIR%"
if "%BUILD_DIR:~-1%"=="\" set "BUILD_DIR=%BUILD_DIR:~0,-1%"
shift /1
goto next

:output_missing
echo error: %~1 needs a directory 1>&2
exit /b 1

:cmake_args
rem %1 splits at "=", so take everything after "-- " from the original command line
if "%~2"=="" goto run
set "CMAKE_ARGS=%ALL_ARGS:*-- =%"

:run
rem setlocal also restores the current directory when the script ends
cd /d "%~dp0.." || exit /b 1
if not defined BUILD_DIR if "%BUILD_TYPE%"=="Release" set "BUILD_DIR=%CD%\build_release"
if not defined BUILD_DIR set "BUILD_DIR=%CD%\build_debug"

if exist "%BUILD_DIR%\CMakeLists.txt" (
    echo error: "%BUILD_DIR%" is a source directory 1>&2
    exit /b 1
)
if not defined CLEAN goto configure
if not exist "%BUILD_DIR%" goto configure
rem --output can name any directory, so only delete what CMake made
if not exist "%BUILD_DIR%\CMakeCache.txt" (
    echo error: not deleting "%BUILD_DIR%": it has no CMakeCache.txt 1>&2
    exit /b 1
)
echo ==^> Deleting "%BUILD_DIR%"
rmdir /s /q "%BUILD_DIR%"
if exist "%BUILD_DIR%" (
    echo error: could not delete "%BUILD_DIR%" 1>&2
    exit /b 1
)

:configure
echo ==^> Configuring "%BUILD_DIR%" (%BUILD_TYPE%)
rem Visual Studio uses --config below; CMAKE_BUILD_TYPE is for single-config generators like Ninja
cmake -S . -B "%BUILD_DIR%" -DCMAKE_BUILD_TYPE=%BUILD_TYPE% %CMAKE_ARGS% || exit /b 1

echo ==^> Building
cmake --build "%BUILD_DIR%" --config %BUILD_TYPE% --parallel || exit /b 1

if not defined RUN_TESTS exit /b 0

echo ==^> Testing
call :run_test engine\test test_ocfengine || exit /b 1
call :run_test tools\respack\test test_respack || exit /b 1
exit /b 0

rem Runs the test %2 in the folder %1. Visual Studio puts it in a folder for the build type
:run_test
set "TEST_EXE=%BUILD_DIR%\%~1\%BUILD_TYPE%\%~2.exe"
if not exist "%TEST_EXE%" set "TEST_EXE=%BUILD_DIR%\%~1\%~2.exe"
"%TEST_EXE%" || exit /b 1
exit /b 0

:help
call :usage
exit /b 0

:usage
echo Usage: scripts\build.bat [debug^|release] [options] [-- ^<cmake configure args^>]
echo(
echo   debug, release   Build type (default: debug). Built in build_debug or build_release
echo(
echo Options:
echo   -o, --output DIR Build in DIR instead, relative to the current directory
echo   -c, --clean      Delete the build directory first
echo   -t, --test       Run the unit tests after building
echo   -h, --help       Show this help
echo(
echo Arguments after -- are passed to the CMake configure step, for example:
echo   scripts\build.bat release -- -DOCF_ENABLE_IMGUI=OFF
echo CMake remembers them in the build directory. To go back, use --clean or set the option again.
exit /b 0
