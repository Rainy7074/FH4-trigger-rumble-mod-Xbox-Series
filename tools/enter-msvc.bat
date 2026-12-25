@echo off
rem Locate Visual Studio 2022 x64 C++ build tools without hard-coding an edition.
rem Call this from another batch file; it leaves the developer environment in the caller.
if /I "%VSCMD_ARG_TGT_ARCH%"=="x64" (
    where cl >nul 2>nul
    if not errorlevel 1 exit /b 0
)

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" goto :have_vswhere
set "VSWHERE=vswhere.exe"
where vswhere.exe >nul 2>nul
if errorlevel 1 goto :missing

:have_vswhere

set "VSINSTALL="
for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2^>nul`) do set "VSINSTALL=%%I"
if not defined VSINSTALL goto :missing
if not exist "%VSINSTALL%\Common7\Tools\VsDevCmd.bat" goto :missing
call "%VSINSTALL%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
if errorlevel 1 goto :missing
if /I not "%VSCMD_ARG_TGT_ARCH%"=="x64" goto :missing
where cl >nul 2>nul
if errorlevel 1 goto :missing
exit /b 0

:missing
echo [toolchain] Visual Studio 2022 C++ x64 build tools were not found.
echo [toolchain] Install the "Desktop development with C++" workload, including MSVC v143 and a Windows SDK.
exit /b 1
