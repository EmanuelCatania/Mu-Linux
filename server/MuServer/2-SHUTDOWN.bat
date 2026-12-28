@echo off
rem Cierra los cuatro servicios en orden inverso: primero el GameServer, asi
rem guarda los personajes conectados mientras el DataServer sigue arriba.

for %%s in (GameServer ConnectServer JoinServer DataServer) do (
    tasklist /FI "IMAGENAME eq %%s.exe" 2>nul | find /I "%%s.exe" >nul && (
        echo Cerrando %%s...
        taskkill /IM %%s.exe >nul
        timeout /t 3 /nobreak >nul
    )
)
echo Listo.
timeout /t 2 /nobreak >nul
