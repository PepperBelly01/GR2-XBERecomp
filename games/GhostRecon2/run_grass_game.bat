@echo off
rem Starts the built game with the game's own grass builder instead of the native one (grass_builder.cpp), to compare
set "GR2_GRASS=game"
call "%~dp0run_game.bat"
