# HOSPITAL MANAGEMENT SYSTEM

**Project Theme:** Hospital Patient Triage & Bed Allocator

Terminal-based Operating Systems project that simulates hospital triage, priority scheduling, IPC, process management, threading, and memory allocation in a single, modular C program.

## Quick Start (Recommended Demo Flow)
```bash
cd /home/muteeba/Hospital_Management_System
make
./scripts/start_hospital.sh --strategy best
./scripts/triage.sh "Ayesha" 22 9
./scripts/stop_hospital.sh
```

## What This Project Demonstrates
- **Process Management:** `fork()` + `execv()` per patient, `SIGCHLD`, `waitpid(WNOHANG)`
- **IPC:** triage FIFO input, discharge FIFO, POSIX shared memory
- **Scheduling:** priority queue + FCFS and Priority simulations
- **Threads & Sync:** receptionist, scheduler, nurse threads with mutexes/conds
- **Semaphores:** ICU + Isolation capacity, producer/consumer queue control
- **Memory Management:** best/first/worst fit, coalescing, fragmentation, paging

## Input and Output (Simple Explanation)
**Input** = run `triage.sh` with:
```
./scripts/triage.sh "<name>" <age> <severity 1-10>
```

**Output** = live, formatted events in the terminal where the hospital is running.  
**Logs** = detailed files in:
```
logs/schedule_log.txt
logs/memory_log.txt
```

View logs with:
```bash
cat logs/schedule_log.txt
cat logs/memory_log.txt
```

## Build and Run Commands
Build:
```bash
make
```

Start hospital:
```bash
./scripts/start_hospital.sh --strategy best
```

Send a patient:
```bash
./scripts/triage.sh "Ayesha" 22 9
```

Stress test (20 rapid patients):
```bash
./scripts/stress_test.sh
```

Stop hospital and cleanup IPC:
```bash
./scripts/stop_hospital.sh
```

## Allocation Strategies
```bash
./scripts/start_hospital.sh --strategy best
./scripts/start_hospital.sh --strategy first
./scripts/start_hospital.sh --strategy worst
```

## Anonymous Pipe Demo (Requirement)
This shows triage data going via an anonymous pipe into admissions:
```bash
./scripts/triage.sh --stdout "Ayesha" 22 9 | ./bin/admissions --run --stdin
```

## Program Architecture (Easy to Explain in Viva)
**Admissions Manager (`admissions.c`)**
- Central controller
- Receives patients from triage FIFO or stdin pipe
- Maintains priority queue
- Allocates beds using chosen strategy
- Forks patient simulator processes
- Handles discharge and frees beds

**Patient Simulator (`patient_simulator.c`)**
- Runs as a separate process
- Prints arrival/treatment/discharge messages
- Sleeps to simulate treatment time
- Writes discharge event to FIFO

**Memory/Beds (`allocator.c`)**
- Ward modeled as a contiguous memory block
- Best/First/Worst fit allocation
- Coalescing on free
- Fragmentation and paging reports

**Scheduling (`scheduler.c`)**
- FCFS and Priority simulations
- Writes Gantt-style output + averages

**IPC (`ipc.c`)**
- Shared memory + semaphores + FIFO helpers

## Terminal Output Example (Clean Format)
```
==================================================
[NEW PATIENT ARRIVAL]
==================================================
Patient ID        : 1
Name              : Ayesha
Age               : 22
Severity          : 9
Priority          : 1
Required Units    : 3

==================================================
[BED ALLOCATION]
==================================================
Strategy Used     : BEST-FIT
Patient ID        : 1
Selected Bed      : ICU
Partition ID      : 0
Units Allocated   : 3

WARD MEMORY MAP
--------------------------------------------------
ICU:
[0-2 OCCUPIED P1] [3-11 FREE]

ISOLATION:
[12-19 FREE]

GENERAL:
[20-31 FREE]
--------------------------------------------------
```

## File Structure
```
Hospital_Management_System/
├── src/              # C source files
├── include/          # headers
├── scripts/          # shell scripts
├── logs/             # schedule_log.txt, memory_log.txt
├── Makefile
└── README.md
```

## Troubleshooting (Common Issues)
- **"Admissions already running"**: stop first with `./scripts/stop_hospital.sh`.
- **"Permission denied" on logs**: use `cat logs/schedule_log.txt`, not `./logs/...`.
