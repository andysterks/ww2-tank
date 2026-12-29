@echo off
setlocal
cd /d "%~dp0"
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VCROOT=%%i"
if not defined VCROOT (
  echo Install Visual Studio C++ Build Tools for x64 to run these native tests.
  exit /b 1
)
call "%VCROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set "CODE=%~dp0..\Source\ForestPatrol\Private"
if not exist "..\Intermediate\RoadTest" mkdir "..\Intermediate\RoadTest"
pushd "..\Intermediate\RoadTest"
if /I "%~1"=="Balance" (
  cl /nologo /W4 /WX /EHsc /O2 /MP4 /std:c++20 /I"%CODE%" "%~dp0Balance.cpp" "%CODE%\Simulation\*.cpp" "%CODE%\Squad\*.cpp" "%CODE%\Art\*.cpp" /Fe:Balance.exe
  if errorlevel 1 exit /b 1
  Balance.exe %2 %3 %4
  goto finish
)
cl /nologo /W4 /WX /EHsc /O2 /std:c++20 /I"%CODE%" "%~dp0RoadTest.cpp" "%CODE%\Simulation\*.cpp" "%CODE%\Squad\*.cpp" "%CODE%\Art\*.cpp" /Fe:RoadTest.exe
if errorlevel 1 exit /b 1
RoadTest.exe
:finish
set RESULT=%ERRORLEVEL%
popd
exit /b %RESULT%
