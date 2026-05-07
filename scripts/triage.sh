#!/bin/bash
# ============================================================
# Project : Hospital Patient Triage & Bed Allocator
# Script  : triage.sh
# Group   : Group XX
# Members : Ali Hassan (24F-1234), Sara Khan (24F-5678)
# Date    : 2026-05-07
# Purpose : Compute triage priority and pipe patient data
#           to the admissions manager process.
# Usage   : ./triage.sh [--stdout] <name> <age> <severity 1-10>
# ============================================================

set -euo pipefail

mode="fifo"
if [[ "${1:-}" == "--stdout" ]]; then
  mode="stdout"
  shift
fi

if [[ $# -ne 3 ]]; then
  echo "Usage: $0 [--stdout] <name> <age> <severity 1-10>"
  exit 1
fi

name="$1"
age="$2"
severity="$3"

if [[ -z "$name" ]]; then
  echo "Error: name must be non-empty."
  exit 1
fi

if ! [[ "$age" =~ ^[0-9]+$ ]]; then
  echo "Error: age must be numeric."
  exit 1
fi

if ! [[ "$severity" =~ ^[0-9]+$ ]]; then
  echo "Error: severity must be numeric."
  exit 1
fi

if (( severity < 1 || severity > 10 )); then
  echo "Error: severity must be between 1 and 10."
  exit 1
fi

if (( severity >= 9 )); then
  priority=1
elif (( severity >= 7 )); then
  priority=2
elif (( severity >= 5 )); then
  priority=3
elif (( severity >= 3 )); then
  priority=4
else
  priority=5
fi

record="${name}|${age}|${severity}|${priority}"

if [[ "$mode" == "stdout" ]]; then
  printf "%s\n" "$record"
  >&2 echo "PIPE MODE: record written to stdout."
  exit 0
fi

fifo="/tmp/triage_fifo"
if [[ ! -p "$fifo" ]]; then
  echo "Error: triage FIFO not found. Run start_hospital.sh first."
  exit 1
fi

printf "%s\n" "$record" > "$fifo"
echo "INPUT SENT -> admissions (Name=$name, Age=$age, Severity=$severity, Priority=$priority)"
echo "OUTPUT appears in the hospital terminal."
