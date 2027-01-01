@echo off
rem The viewer with a Gaussian splat around the robot:
rem
rem   hexapod-viewer-splat.bat C:\splats\room.ply
rem
rem or drop the file onto this one. It stands beside hexapod-viewer.exe, and needs
rem Vulkan and a graphics card of its own.
if "%~1"=="" (
  echo usage: %~nx0 file.ply
  pause
  exit /b 2
)
start "" "%~dp0hexapod-viewer.exe" --rendering-method forward_plus -- "--splat=%~f1"
