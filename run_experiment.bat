@echo off
REM Lab 4.1 experiment runner for student number 431520
REM This script starts 6 writers and 6 readers = 12 processes.
REM Number of buffer pages = 11, so the requirement is satisfied.

if not exist logs mkdir logs

echo Starting first writer to create shared memory...
start "Writer 1" Writer.exe 8

timeout /t 1 > nul

echo Starting other writers...
start "Writer 2" Writer.exe 8
start "Writer 3" Writer.exe 8
start "Writer 4" Writer.exe 8
start "Writer 5" Writer.exe 8
start "Writer 6" Writer.exe 8

timeout /t 1 > nul

echo Starting readers...
start "Reader 1" Reader.exe 8
start "Reader 2" Reader.exe 8
start "Reader 3" Reader.exe 8
start "Reader 4" Reader.exe 8
start "Reader 5" Reader.exe 8
start "Reader 6" Reader.exe 8

echo All processes started. Wait until windows close, then run plot_results.py.
pause
