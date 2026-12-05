@echo off
rem Diagnostic: draws the water's ripple flipbook (normal maps 0x02BB0000-0x02C70000, found 2026-11-19) as one fixed
rem picture (XBE_PIN_TEX). If the water stops flickering, the flicker is the flipbook animation itself.
set "XBE_PIN_TEX=02BB0000-02C70000"
call "%~dp0run_game.bat"
