@echo off
rem SPDX-License-Identifier: GPL-2.0-or-later
rem Lets you fly your ship in the running game. It uses the Python of the release it lies in, else the one on this PC.
setlocal
title Ship flight
cd /d "%~dp0"
set "PY=..\..\bin\python\python.exe"
if exist "%PY%" goto start
set "PY=py.exe"
where py.exe >nul 2>nul
if errorlevel 1 set "PY=python.exe"
:start
"%PY%" ship_flight.py %*
if errorlevel 1 pause
