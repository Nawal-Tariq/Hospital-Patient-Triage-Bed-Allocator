#!/bin/bash
# ============================================================
# Project : Hospital Patient Triage & Bed Allocator
# Script  : start_hospital.sh
# Group   : Group XX
# Members : Ali Hassan (24F-1234), Sara Khan (24F-5678)
# Date    : 2026-05-07
# Purpose : Initialize IPC resources and start admissions.
# Usage   : ./start_hospital.sh [--strategy best|first|worst]
# ============================================================

set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN_DIR="${ROOT_DIR}/bin"

FIFO_TRIAGE="/tmp/triage_fifo"
FIFO_DISCHARGE="/tmp/discharge_fifo"
PID_FILE="/tmp/hospital_admissions.pid"

strategy="best"
if [[ $# -ge 2 && "$1" == "--strategy" ]]; then
  strategy="$2"
fi

if [[ -f "$PID_FILE" ]]; then
  if kill -0 "$(cat "$PID_FILE")" >/dev/null 2>&1; then
    echo "Admissions already running (PID $(cat "$PID_FILE"))."
    exit 0
  fi
  rm -f "$PID_FILE"
fi

mkdir -p "${ROOT_DIR}/logs"

"${BIN_DIR}/admissions" --init

rm -f "$FIFO_TRIAGE" "$FIFO_DISCHARGE"
mkfifo "$FIFO_TRIAGE"
mkfifo "$FIFO_DISCHARGE"

"${BIN_DIR}/admissions" --run --strategy "$strategy" &
echo $! > "$PID_FILE"

echo "============================================================"
echo "Hospital started (PID $(cat "$PID_FILE"))."
echo "Ward Capacity: ICU=4, Isolation=4, General=12"
echo "Triage FIFO: $FIFO_TRIAGE"
echo "Discharge FIFO: $FIFO_DISCHARGE"
echo "INPUT  : ./scripts/triage.sh \"Name\" <age> <severity 1-10>"
echo "OUTPUT : This terminal shows live events."
echo "LOGS   : logs/schedule_log.txt , logs/memory_log.txt"
echo "============================================================"
