@echo off
REM CastleCrashers Master Menu v0.9.0 - desinstalador manual (Windows)
REM Uso: desinstalar.bat ["<pasta do CastleCrashers>"]
setlocal
cd /d "%~dp0"
set "GAME=%~1"
if not defined GAME (
  for /f "usebackq delims=" %%D in (`powershell -NoProfile -ExecutionPolicy Bypass -Command "$roots=@(); try{$roots+= (Get-ItemProperty 'HKCU:\Software\Valve\Steam').SteamPath}catch{}; try{$roots+= (Get-ItemProperty 'HKLM:\SOFTWARE\WOW6432Node\Valve\Steam').InstallPath}catch{}; try{$roots+= (Get-ItemProperty 'HKLM:\SOFTWARE\Valve\Steam').InstallPath}catch{}; $found=$null; foreach($r in $roots){ if(-not $r -or $found){continue}; $vdf=Join-Path $r 'steamapps\libraryfolders.vdf'; $libs=@($r); if(Test-Path $vdf){ $libs += (Get-Content $vdf | ForEach-Object { if($_ -match '\"path\"\s*\"([^\"]+)\"'){ $Matches[1].Replace('\\\\','\') } }) }; foreach($lib in $libs){ $c=Join-Path $lib 'steamapps\common\CastleCrashers'; if(Test-Path (Join-Path $c 'castle.exe')){ $found=$c; break } } }; if($found){ $found }"` ) do set "GAME=%%D"
)
if not defined GAME set "GAME=C:\Program Files (x86)\Steam\steamapps\common\CastleCrashers"
if not exist "%GAME%\castle.exe" (
  echo Nao achei o Castle Crashers em: %GAME%
  pause
  exit /b 1
)
tasklist /FI "IMAGENAME eq castle.exe" 2>nul | find /I "castle.exe" >nul
if not errorlevel 1 (
  echo O Castle Crashers esta aberto. Feche o jogo e rode de novo.
  pause
  exit /b 1
)
if exist "%GAME%\dinput8.dll" (
  del /Q "%GAME%\dinput8.dll"
  echo removido: %GAME%\dinput8.dll
)
for /f "delims=" %%B in ('dir /B /O-D "%GAME%\dinput8.dll.bak-*" 2^>nul') do (
  copy /Y "%GAME%\%%B" "%GAME%\dinput8.dll" >nul
  echo restaurado backup: %GAME%\%%B
  goto :done
)
echo Nenhum backup encontrado; pasta limpa.
:done
echo castlebots.ini/castlebots.log ficam na pasta do jogo (apague se quiser zerar).
pause
exit /b 0
