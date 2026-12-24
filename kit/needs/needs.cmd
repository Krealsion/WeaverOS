@echo off
rem  What WeaverOS wants from outside: looks what is there, and gets what is missing once you said yes (docs/needs.md).
rem  It needs nothing but Windows' own PowerShell. A double-click is enough; `needs.cmd applications` says what it is for.
setlocal EnableExtensions DisableDelayedExpansion
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0needs.ps1" %*
set "CODE=%ERRORLEVEL%"
if "%~1"=="" pause
exit /b %CODE%
