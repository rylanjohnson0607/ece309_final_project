@echo off
setlocal
if exist "%LOCALAPPDATA%\Programs\Microsoft VS Code\bin\code" set "PATH=%LOCALAPPDATA%\Programs\Microsoft VS Code\bin;%PATH%"
if exist "%ProgramFiles%\Microsoft VS Code\bin\code" set "PATH=%ProgramFiles%\Microsoft VS Code\bin;%PATH%"
wsl.exe --cd "%~dp0." --exec bash -c "code ."
if errorlevel 1 pause
