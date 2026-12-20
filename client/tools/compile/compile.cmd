@echo off
rem compile.cmd - corre compile.sh con la consola de Git (Git Bash).
rem Doble clic, o desde una consola: client\tools\compile\compile.cmd [--yes]
setlocal
set "GITBASH="
for %%G in ("%ProgramFiles%\Git\bin\bash.exe" "%ProgramFiles(x86)%\Git\bin\bash.exe" "%LocalAppData%\Programs\Git\bin\bash.exe") do (
    if exist %%G if not defined GITBASH set "GITBASH=%%~G"
)
if not defined GITBASH (
    echo Falta Git para Windows, que trae la consola donde corre el script.
    echo Instalalo con:  winget install Git.Git
    echo y volve a abrir este archivo.
    pause
    exit /b 1
)
"%GITBASH%" "%~dp0compile.sh" %*
set "RC=%ERRORLEVEL%"
rem Con doble clic la ventana se cierra sola: se deja abierta para leer el resultado.
echo %CMDCMDLINE% | find /i "%~nx0" >nul && pause
exit /b %RC%
