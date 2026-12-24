@echo off
rem  WeaverOS: sets it up, and says what is wrong when something is (docs/setup.md). A double-click is enough.
rem  With Python 3.10 or newer it is kit\setup\setup.py. Without, it is the short look below, which wants nothing that
rem  is not in Windows or in this folder: a folder that was handed out built runs without Python.
setlocal EnableExtensions DisableDelayedExpansion
set "HERE=%~dp0"
set "PY="
set "CODE=0"
call :find
if not defined PY goto without

:with
%PY% -B "%HERE%kit\setup\setup.py" %*
set "CODE=%ERRORLEVEL%"
goto end

rem  ---- one that was put in a moment ago is not on this window's PATH yet, so it is looked for where its installer puts it ----
:find
call :try py -3
if not defined PY call :try python
if not defined PY for /d %%D in ("%LOCALAPPDATA%\Programs\Python\Python3*") do if not defined PY call :try "%%~D\python.exe"
exit /b 0

rem  ---- whether this is a Python that is new enough. Windows' own `python` only offers the Store, and fails here ----
:try
%* -c "import sys; sys.exit(sys.version_info < (3, 10))" >nul 2>nul && set "PY=%*"
exit /b 0

:without
if exist "%HERE%CMakeLists.txt" goto clone
echo WeaverOS: what is here  (the short look, as there is no Python on this PC; what you do yourself needs none)
echo.
set "GONE="
for %%F in (weaveros.exe SDL3.dll parts\weaveros-keeper.exe parts\weaveros-root.exe session\living-session.exe session\living-core.dll session\SDL3.dll session\wasmtime.dll) do if not exist "%HERE%%%F" call :gone %%F
if defined GONE goto broken
echo   ok  This folder    whole
set "H=%WEAVEROS_HOME%"
if not defined H if defined WEAVEROS_DATA set "H=%WEAVEROS_DATA%\session"
if not defined H set "H=%USERPROFILE%\.weaveros\session"
set "RUNS="
rem  From here by a short name: a path with & or brackets in it does not come through `for`.
cd /d "%HERE%"
for /f "tokens=1-3" %%A in ('parts\weaveros-keeper.exe status --home "%H%" 2^>nul') do if "%%A %%B"=="session: pid" set "RUNS=%%C"
if defined RUNS echo   ok  The session    it runs (process %RUNS%)
if defined RUNS goto agents
set "CODE=1"
if not exist "%H%\guests.json" (
  echo   --  The session    not started yet
  echo.
  echo Open the terminal, weaveros.exe: it asks your name, and starts the session.
  goto agents
)
echo   --  The session    not running
echo.
echo Open the terminal, weaveros.exe, and type: start
if exist "%H%\keeper.log" (
  echo If it does not stay up, this is what was written down last:
  parts\weaveros-keeper.exe status --home "%H%"
)
:agents
echo.
echo An agent comes in with tools that take Python 3.10 or newer. Once that is here, this looks further, and mends more:
echo needs.cmd in the folder kit\needs shows what more can be done, and gets what that takes once you say yes.
echo.
set "SAID=n"
if "%~1"=="" set "SAID="
if "%~1"=="" set /p "SAID=Enter: open the terminal now    n: not now > " || set "SAID=n"
if not defined SAID start "" "%HERE%weaveros.exe"
goto end

:gone
if not defined GONE echo   --  This folder    not whole: %1 is missing
set "GONE=1"
exit /b 0

:broken
set "CODE=1"
echo.
echo The programs in this folder need each other. This is what is left when one file is taken out of the .zip, or a virus
echo scanner takes one away.
if exist "%HERE%unins000.exe" echo Open the installer that you had it from once more: it puts each file there again, and all you made stays.
if not exist "%HERE%unins000.exe" echo Unpack the whole .zip once more, into a folder of its own such as C:\WeaverOS.
goto end

:clone
echo This is WeaverOS's source, and building it takes what is not here yet.
echo.
rem  The helper shows all of it, and asks. It takes no Python itself.
set "ONLY="
if not "%~1"=="" set "ONLY=--dry-run"
call "%HERE%kit\needs\needs.cmd" build %ONLY%
set "CODE=%ERRORLEVEL%"
call :find
if defined PY goto with
goto end

:end
rem  Opened by a double-click, the window would be gone before it was read.
if "%~1"=="" pause
exit /b %CODE%
