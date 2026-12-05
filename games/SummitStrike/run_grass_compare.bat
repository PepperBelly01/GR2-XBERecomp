@echo off
rem Starts the game with the grass builder compared: one frame in every 600 the blades are built both ways (the
rem game's and grass_builder.cpp's) and the log says MATCH or DIFFER ("grass builder compare")
cd /d "%~dp0out\build\release"
set GR2_GRASS=compare
echo RUN_STARTED %date% %time% > "%~dp0run_log.txt"
"%~dp0out\build\release\SummitStrike.exe" >> "%~dp0run_log.txt" 2>&1
echo RUN_EXIT %errorlevel% %date% %time% >> "%~dp0run_log.txt"
