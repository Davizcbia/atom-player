@echo off
rem Builds Atom Player into .\build (or the folder given) and copies Qt's files next to it.
rem Needs: Visual Studio 2022 (C++), Qt 6.10 or later for MSVC 2022 x64, ONNX Runtime 1.32 in third\onnxruntime (see README).
rem Set QTDIR if Qt is somewhere else.
if "%QTDIR%"=="" set QTDIR=C:\Qt\6.12.0\msvc2022_64
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
set PATH=C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\Ninja;%PATH%
cd /d "%~dp0"
set OUT=%1
if "%OUT%"=="" set OUT=build
if not exist %OUT%\CMakeCache.txt cmake -S . -B %OUT% -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=%QTDIR% || exit /b 1
cmake --build %OUT% || exit /b 1
rem Qt's qsb gives up on a shader that takes the compiler longer than half a minute (when the computer is busy) and says nothing: the
rem program would then compile it itself at every start. Those are found here and done again, few at a time.
for /l %%n in (1,1,3) do call :look || cmake --build %OUT% -j 2 || exit /b 1
call :look || (echo ERROR: some shaders are still not compiled & exit /b 1)
if not exist %OUT%\Qt6Gui.dll %QTDIR%\bin\windeployqt.exe --release --no-translations %OUT%\AtomPlayer.exe >nul
exit /b 0

:look
set BAD=0
for %%f in (%OUT%\.qsb\shaders\*.qsb) do %QTDIR%\bin\qsb.exe --dump "%%f" | findstr /c:"DXBC" >nul || (echo not compiled: %%~nf & del "%%f" & set BAD=1)
exit /b %BAD%
