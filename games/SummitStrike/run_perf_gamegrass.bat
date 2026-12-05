@echo off
rem run_perf.bat with the game's own grass builder (GR2_GRASS=game), to compare with grass_builder.cpp's: the same
rem spot in each, "perf:" lines in run_log_gamegrass.txt (its own log, so a run_perf.bat after it keeps it)
set XBE_PERF=1
set GR2_GRASS=game
cd /d "%~dp0out\build\release"
echo RUN_STARTED %date% %time% > "%~dp0run_log_gamegrass.txt"
"%~dp0out\build\release\SummitStrike.exe" >> "%~dp0run_log_gamegrass.txt" 2>&1
echo RUN_EXIT %errorlevel% %date% %time% >> "%~dp0run_log_gamegrass.txt"
