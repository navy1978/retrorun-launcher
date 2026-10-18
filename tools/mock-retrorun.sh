#!/bin/sh
set -eu
ROM="${1:-}"
SYSTEM="${2:-unknown}"
echo "[mock-retrorun] system: $SYSTEM"
echo "[mock-retrorun] rom: $ROM"
echo "[mock-retrorun] simulating RetroRun for 2 seconds..."
sleep 2
echo "[mock-retrorun] exit"
