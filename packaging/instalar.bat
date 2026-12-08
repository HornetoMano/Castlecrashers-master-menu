@echo off
REM CastleCrashers Master Menu v0.9.0 - instalador manual (Windows)
REM Uso: instalar.bat ["<pasta do CastleCrashers>"]
setlocal
cd /d "%~dp0"
set "GAME=%~1"
if not defined GAME (
  for /f "usebackq delims=" %%D in (`powershell -NoProfile -ExecutionPolicy Bypass -Command "$roots=@(); try{$roots+= (Get-ItemProperty 'HKCU:\Software\Valve\Steam').SteamPath}catch{}; try{$roots+= (Get-ItemProperty 'HKLM:\SOFTWARE\WOW6432Node\Valve\Steam').InstallPath}catch{}; try{$roots+= (Get-ItemProperty 'HKLM:\SOFTWARE\Valve\Steam').InstallPath}catch{}; $found=$null; foreach($r in $roots){ if(-not $r -or $found){continue}; $vdf=Join-Path $r 'steamapps\libraryfolders.vdf'; $libs=@($r); if(Test-Path $vdf){ $libs += (Get-Content $vdf | ForEach-Object { if($_ -match '\"path\"\s*\"([^\"]+)\"'){ $Matches[1].Replace('\\\\','\') } }) }; foreach($lib in $libs){ $c=Join-Path $lib 'steamapps\common\CastleCrashers'; if(Test-Path (Join-Path $c 'castle.exe')){ $found=$c; break } } }; if($found){ $found }"` ) do set "GAME=%%D"
)
if not defined GAME set "GAME=C:\Program Files (x86)\Steam\steamapps\common\CastleCrashers"
if not exist "%GAME%\castle.exe" (
  echo Nao achei o Castle Crashers em: %GAME%
  echo Rode assim: instalar.bat "C:\caminho\da\sua\SteamLibrary\steamapps\common\CastleCrashers"
  pause
  exit /b 1
)
tasklist /FI "IMAGENAME eq castle.exe" 2>nul | find /I "castle.exe" >nul
if not errorlevel 1 (
  echo O Castle Crashers esta aberto. Feche o jogo e rode de novo.
  pause
  exit /b 1
)
if not exist "%~dp0dinput8.dll" (
  echo dinput8.dll nao encontrado nesta pasta.
  pause
  exit /b 1
)
if exist "%GAME%\dinput8.dll" (
  set "STAMP=%DATE:~-4%%DATE:~4,2%%DATE:~7,2%-%TIME:~0,2%%TIME:~3,2%%TIME:~6,2%"
  set "STAMP=%STAMP: =0%"
  copy /Y "%GAME%\dinput8.dll" "%GAME%\dinput8.dll.bak-%STAMP%" >nul
  echo Backup criado: "%GAME%\dinput8.dll.bak-%STAMP%"
)
copy /Y "%~dp0dinput8.dll" "%GAME%\dinput8.dll" >nul
if errorlevel 1 (
  echo Erro ao copiar. Rode como administrador ou verifique permissoes da pasta.
  pause
  exit /b 1
)
echo.
echo Mod instalado em: %GAME%\dinput8.dll
echo Abra o Castle Crashers e aperte F7 no jogo para abrir o menu.
pause
exit /b 0
