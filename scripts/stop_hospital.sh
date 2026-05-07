#!/bin/bash
# ============================================================
# Project : Hospital Patient Triage & Bed Allocator
# Script  : stop_hospital.sh
# Group   : Group XX
# Members : Ali Hassan (24F-1234), Sara Khan (24F-5678)
# Date    : 2026-05-07
# Purpose : Stop admissions and clean IPC resources.
# Usage   : ./stop_hospital.sh
# ============================================================

set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN_DIR="${ROOT_DIR}/bin"

FIFO_TRIAGE="/tmp/triage_fifo"
FIFO_DISCHARGE="/tmp/discharge_fifo"
PID_FILE="/tmp/hospital_admissions.pid"

if [[ -f "$PID_FILE" ]]; then
  pid="$(cat "$PID_FILE")"
  if kill -0 "$pid" >/dev/null 2>&1; then
    echo "Stopping admissions (PID $pid)..."
    kill -TERM "$pid"
    for _ in {1..10}; do
      if kill -0 "$pid" >/dev/null 2>&1; then
        sleep 0.5
      else
        break
      fi
    done
  else
    "${BIN_DIR}/admissions" --summary || true
  fi
else
  echo "No PID file found."
fi

"${BIN_DIR}/admissions" --cleanup

rm -f "$FIFO_TRIAGE" "$FIFO_DISCHARGE" "$PID_FILE"
echo "Hospital stopped and IPC resources cleaned."
