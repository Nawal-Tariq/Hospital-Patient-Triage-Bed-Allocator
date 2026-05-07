#!/bin/bash
# ============================================================
# Project : Hospital Patient Triage & Bed Allocator
# Script  : stress_test.sh
# Group   : Group XX
# Members : Ali Hassan (24F-1234), Sara Khan (24F-5678)
# Date    : 2026-05-07
# Purpose : Generate rapid patient arrivals for stress test.
# Usage   : ./stress_test.sh
# ============================================================

set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TRIAGE="${ROOT_DIR}/scripts/triage.sh"

for i in $(seq 1 20); do
  name="Patient${i}"
  age=$((18 + (RANDOM % 60)))
  severity=$((1 + (RANDOM % 10)))
  "$TRIAGE" "$name" "$age" "$severity" &
  sleep 0.05
done

wait
echo "Stress test complete: 20 patients queued."
