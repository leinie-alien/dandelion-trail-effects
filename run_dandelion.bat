@echo off
setlocal
set "BUILD_DIR=%~dp0build"
set "APP=%BUILD_DIR%\Release\dandelion.exe"
if not exist "%APP%" (
    echo Release executable not found: "%APP%"
    echo Build first: cmake -S . -B build -DCMAKE_CXX_FLAGS="/DWIN32 /D_WINDOWS /EHsc"
    echo             cmake --build build --config Release --target dandelion --parallel 4
    exit /b 1
)
if not exist "%BUILD_DIR%\resources\trail\shaders\trail.vert" (
    echo Trail resources not found in "%BUILD_DIR%\resources".
    echo Re-run CMake configure to copy resources into the build directory.
    exit /b 1
)
pushd "%BUILD_DIR%"
"%APP%" %*
set "APP_EXIT=%ERRORLEVEL%"
popd
exit /b %APP_EXIT%
