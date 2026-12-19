@echo off
setlocal
for /f "delims=" %%G in ('git --exec-path') do set "GIT_EXEC=%%G"
if not exist "%GIT_EXEC%/../../../bin/bash.exe" (
  echo Git for Windows with Git Bash is required. 1>&2
  exit /b 1
)
"%GIT_EXEC%/../../../bin/bash.exe" "%~dp0arc" %*
exit /b %errorlevel%
