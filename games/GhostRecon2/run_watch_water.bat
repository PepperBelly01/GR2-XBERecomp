@echo off
rem Diagnostic: logs, once a frame for 300 frames, the water's offscreen target (0x03459000) draws: their texture data
rem and hardware vertex constant 7 (the ripple scale) as "watch data:" lines, plus who writes constant 7 ("constant
rem c-89" lines). Stand by the water as soon as you can.
set "XBE_WATCH_RT=03459000"
set "XBE_WATCH_CONST=7"
call "%~dp0run_game.bat"
