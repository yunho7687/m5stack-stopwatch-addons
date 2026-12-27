#!/bin/bash
# Sends the CPU, GPU, temperature, memory and power of this Mac to the StopWatch while its app Monitor is open.
# Double-click it once after each login. It runs in the background and installs nothing.
# The program itself follows after the last line, compressed. Its source is main/apps/app_monitor/mac/stopwatch_monitor.c.
folder=$(mktemp -d) || exit 1
trap 'rm -rf "$folder"' EXIT  # A program that runs does not need its file.
program=$folder/stopwatch-monitor
tail -c +@OFFSET@ "$0" | gunzip > "$program" && chmod +x "$program" || exit 1

if "$program" status; then
    read -r -p 'StopWatch Monitor is already running. Press Return to start it again, or type s to stop it: ' answer
    if [[ $answer == [sS]* ]]; then
        "$program" stop && echo 'Stopped.'
        exit
    fi
fi
if "$program" start; then
    echo 'StopWatch Monitor runs in the background until you log out. You can close this window.'
else
    echo 'StopWatch Monitor did not start. It needs a Mac with Apple silicon.'
fi
exit
