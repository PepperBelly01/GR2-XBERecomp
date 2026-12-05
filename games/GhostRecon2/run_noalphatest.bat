@echo off
rem Diagnostic: starts the game with the alpha test turned off in the renderer (XBE_NO_ALPHATEST), verbose log.
rem Shows whether something invisible is being thrown away by the alpha test.
set "XBE_NO_ALPHATEST=1"
call "%~dp0run_verbose.bat"
