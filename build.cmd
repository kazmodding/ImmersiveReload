@echo off
rem Builds ImmersiveReload.asi into build\ with MSVC (Visual Studio Build Tools) or MinGW-w64 g++.
setlocal
cd /d "%~dp0"
if not exist build mkdir build

where cl >nul 2>nul && goto msvc

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
  for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
    if exist "%%i\VC\Auxiliary\Build\vcvars64.bat" (
      call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
      goto msvc
    )
  )
)

where g++ >nul 2>nul && goto mingw

echo No C++ compiler found. Install Visual Studio Build Tools (C++ workload) or MinGW-w64.
exit /b 1

:msvc
cl /nologo /std:c++17 /utf-8 /O2 /EHsc /MT /W4 /LD src\ImmersiveReload.cpp /Fo:build\ /Fe:build\ImmersiveReload.asi user32.lib kernel32.lib /link /NOLOGO
if errorlevel 1 exit /b 1
goto done

:mingw
g++ -std=c++17 -O2 -Wall -shared -static -static-libgcc -static-libstdc++ -o build\ImmersiveReload.asi src\ImmersiveReload.cpp
if errorlevel 1 exit /b 1

:done
copy /y ImmersiveReload.ini build\ImmersiveReload.ini >nul
echo Built build\ImmersiveReload.asi
