@echo off
rem Arranca los cuatro servicios en orden: DataServer, JoinServer,
rem ConnectServer y GameServer. Cada uno corre en su carpeta, junto a su .ini.
rem Antes de usarlo: compilar (README, "Compilar y correr en Windows") y copiar
rem cada .exe a su carpeta. MySQL tiene que estar corriendo.

setlocal
set "ROOT=%~dp0"

call :Arrancar "DataServer"    "%ROOT%MySQL\DataServer" || exit /b 1
call :Arrancar "JoinServer"    "%ROOT%MySQL\JoinServer" || exit /b 1
call :Arrancar "ConnectServer" "%ROOT%ConnectServer" || exit /b 1
call :Arrancar "GameServer"    "%ROOT%GameServer" || exit /b 1
exit /b 0

:Arrancar
if not exist "%~2\%~1.exe" (
    echo Falta %~2\%~1.exe: compilalo y copialo a esa carpeta.
    pause
    exit /b 1
)
echo Arrancando %~1...
start "%~1" /D "%~2" "%~2\%~1.exe"
rem Espera a que el servicio abra su puerto antes de arrancar el siguiente.
timeout /t 3 /nobreak >nul
exit /b 0
