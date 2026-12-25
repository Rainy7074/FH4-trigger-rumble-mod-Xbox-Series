@echo off
setlocal EnableExtensions

rem Source build only. The published player DLL at the repository root is never overwritten.
set "ROOT=%~dp0"
set "OUT=%ROOT%build"
set "OBJ=%ROOT%obj\release"

call "%ROOT%tools\enter-msvc.bat"
if errorlevel 1 exit /b 1

if exist "%OBJ%" rmdir /s /q "%OBJ%"
if exist "%OUT%\xinput1_3.dll" del /q "%OUT%\xinput1_3.dll"
if not exist "%OUT%" mkdir "%OUT%"
if not exist "%OBJ%" mkdir "%OBJ%"

set "CXXFLAGS=/nologo /std:c++20 /EHsc /O2 /MT /W3 /utf-8 /DNDEBUG /D_CRT_SECURE_NO_WARNINGS /DWIN32_LEAN_AND_MEAN /DNOMINMAX"

echo [build] xinput1_3.dll ^(full-detail, x64^)
cl %CXXFLAGS% /LD /Fo"%OBJ%\\" /Fe"%OUT%\xinput1_3.dll" ^
    "%ROOT%src\dllmain.cpp" "%ROOT%src\haptics.cpp" ^
    "%ROOT%src\out_gameinput.cpp" "%ROOT%src\out_wgi.cpp" ^
    "%ROOT%src\iatredirect.cpp" ^
    /link /DEF:"%ROOT%src\xinput1_3.def" /OPT:NOICF WindowsApp.lib
if errorlevel 1 exit /b 1

for /f "usebackq delims=" %%H in (`powershell.exe -NoProfile -Command "(Get-FileHash -Algorithm SHA256 -LiteralPath '%OUT%\xinput1_3.dll').Hash"`) do set "BUILT_SHA=%%H"
if not defined BUILT_SHA (
    echo [build] Could not calculate SHA-256 with PowerShell.
    exit /b 1
)
echo [build] SHA-256: %BUILT_SHA%
echo [build] Output: %OUT%\xinput1_3.dll
echo [build] This is a fresh source build. The original player DLL at the repository root is unchanged.
exit /b 0
