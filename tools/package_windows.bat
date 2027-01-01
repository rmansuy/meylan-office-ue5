@echo off
rem Makes the version of the game for Windows, in Saved\Share\MeylanOffice-Windows.zip.
rem To start on Windows, with Unreal Engine 5.9 and Visual Studio 2022 (see README.md).
setlocal
for %%I in ("%~dp0..") do set "project=%%~fI"
if not defined UNREAL_ENGINE set "UNREAL_ENGINE=C:\Program Files\Epic Games\UE_5.9"
if not exist "%UNREAL_ENGINE%\Engine\Build\BatchFiles\RunUAT.bat" (
	echo Unreal Engine 5.9 is not in "%UNREAL_ENGINE%".
	echo Install it, or give its folder:  set UNREAL_ENGINE=D:\Epic Games\UE_5.9
	goto failed
)

set "share=%project%\Saved\Share"
call "%UNREAL_ENGINE%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%project%\MeylanOffice.uproject" -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -prereqs -archive -archivedirectory="%share%" -nodebuginfo -unattended -utf8output
if errorlevel 1 goto failed

if not exist "%share%\Windows\Licences" mkdir "%share%\Windows\Licences"
for %%N in (furniture trees cars arsenal people sounds music) do copy /y "%project%\Import\%%N\LICENSE.txt" "%share%\Windows\Licences\%%N.txt" >nul
powershell -NoProfile -Command "Compress-Archive -Force -Path '%share%\Windows\*' -DestinationPath '%share%\MeylanOffice-Windows.zip'"
if errorlevel 1 goto failed

echo.
echo Done: %share%\MeylanOffice-Windows.zip
pause
exit /b 0

:failed
echo.
echo The game was not made. The first error above says why.
pause
exit /b 1
