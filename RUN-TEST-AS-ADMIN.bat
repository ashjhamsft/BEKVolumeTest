@echo off
echo ============================================
echo BEK Volume Test Runner
echo ============================================
echo.
echo Running PowerShell test...
echo.

PowerShell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0test-bek-volume.ps1"

echo.
echo ============================================
echo Test completed. Check the log files in:
echo %~dp0
echo.
echo Look for: test-results-*.txt
echo ============================================
echo.
pause
