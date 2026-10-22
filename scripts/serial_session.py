#!/usr/bin/env python3
"""Keep CP210x open across boot, host measurement, and diagnostics.

Opening the device can glitch reset-control lines even with initial values set.
Do not reopen it for an out-of-window command: use this persistent session.
Commands on stdin: s (stacks), x (Agent check/cleanup), q (cleanup), e (A error probe), reset, exit.
"""
import argparse, select, sys, serial
from esp_pylib.serial_reset import hard_reset

p = argparse.ArgumentParser()
p.add_argument("device")
p.add_argument("log")
a = p.parse_args()
s = serial.Serial(baudrate=115200, timeout=0.1, exclusive=True)
s.dtr = False
s.rts = False
s.port = a.device
s.open()
with open(a.log, "xb") as log:
    hard_reset(s)
    while True:
        readable, _, _ = select.select([s, sys.stdin], [], [], 0.2)
        if s in readable:
            chunk = s.read(s.in_waiting or 1)
            log.write(chunk)
            log.flush()
            sys.stdout.buffer.write(chunk)
            sys.stdout.buffer.flush()
        if sys.stdin in readable:
            command = sys.stdin.readline().strip()
            if command == "exit":
                break
            if command == "reset":
                hard_reset(s)
            elif command in ("s", "x", "q", "e"):
                s.write(command.encode())
                s.flush()
s.close()
