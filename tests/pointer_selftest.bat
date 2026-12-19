@echo off
rem pointer_selftest.bat: the pointer self-test for Windows display scaling (runtime/pointer_test.h).
rem Put it beside dsun.exe and double-click it. Dark Sun Recompiled starts Shattered Lands, goes past the
rem intro to the title menu, and moves the Windows pointer itself through a grid of its window at several
rem window sizes and then full screen (about four minutes). Leave the mouse alone until the window closes.
rem The trace and the shots go into a zip beside this file: pointer-selftest-<scaling>.zip. Run it once at each
rem display scaling (Settings, System, Display, Scale: 100%, 125%, 150%, 175%) and send the zips.
setlocal
cd /d "%~dp0"
set SCALE=%1
if "%SCALE%"=="" set /p SCALE=Display scaling now, in percent (100, 125, 150 or 175): 
set DS_GAME=ds1
set DS_POINTER_SELFTEST=1
set DS_POINTER_SELFTEST_DIR=%~dp0pointer-selftest-%SCALE%
if exist "%DS_POINTER_SELFTEST_DIR%" rmdir /s /q "%DS_POINTER_SELFTEST_DIR%"
dsun.exe --seconds 330
copy /y dsun.log "%DS_POINTER_SELFTEST_DIR%\dsun.log" >nul
powershell -NoProfile -Command "Compress-Archive -Force -Path '%DS_POINTER_SELFTEST_DIR%\*' -DestinationPath '%~dp0pointer-selftest-%SCALE%.zip'"
echo The results are in pointer-selftest-%SCALE%.zip
pause
