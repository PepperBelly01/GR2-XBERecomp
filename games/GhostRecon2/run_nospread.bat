@echo off
rem Diagnostic: the scope picture is not spread to 4:3 (XBE_NO_SPREAD, SDK d3d12.cpp UploadConstants). If the
rem stray dot by the reticle is gone, the spread makes it; if it stays, the reticle pieces' placement does.
set "XBE_NO_SPREAD=1"
call "%~dp0run_game.bat"
