@echo off
rem Diagnostic: logs who writes hardware vertex constant 7 (D3D c-89, "c[7]" in the generated HLSL), which the water's ripple map coordinates
rem read, as "constant c7" lines in run_log.txt.
set "XBE_WATCH_CONST=7"
call "%~dp0run_game.bat"
