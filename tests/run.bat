@echo off
setlocal EnableExtensions
set "ROOT=%~dp0"
set "REPO=%ROOT%.."

call "%REPO%\tools\enter-msvc.bat"
if errorlevel 1 exit /b 1

set "OUT=%REPO%\obj\tests"
if exist "%OUT%" rmdir /s /q "%OUT%"
if not exist "%OUT%" mkdir "%OUT%"

pushd "%OUT%"
set "CXXFLAGS=/nologo /std:c++20 /EHsc /O2 /MT /W3 /utf-8 /DWIN32_LEAN_AND_MEAN /DNOMINMAX"
cl %CXXFLAGS% /LD "%ROOT%proxy_tests.cpp" /Fe:fh4_test_proxy.dll /link /DEF:"%ROOT%proxy_tests.def" /OPT:NOICF
if errorlevel 1 goto :fail
cl %CXXFLAGS% /LD "%ROOT%import_fixture.cpp" /Fe:import_fixture.dll /link fh4_test_proxy.lib
if errorlevel 1 goto :fail
cl %CXXFLAGS% "%ROOT%test_runner.cpp" /Fe:regression_tests.exe /link fh4_test_proxy.lib
if errorlevel 1 goto :fail
regression_tests.exe
if errorlevel 1 goto :fail
popd
exit /b 0

:fail
popd
exit /b 1
