#ifndef CONSTANTS_H
#define CONSTANTS_H

#define PROJECT_NAME "Hospital Patient Triage & Bed Allocator"

#define SHM_NAME "/hospital_ward_shm"
#define FIFO_TRIAGE "/tmp/triage_fifo"
#define FIFO_DISCHARGE "/tmp/discharge_fifo"

#define SEM_ICU_NAME "/sem_icu_limit"
#define SEM_ISO_NAME "/sem_iso_limit"

#define ICU_CAPACITY 4
#define ISO_CAPACITY 4
#define GEN_CAPACITY 12

#define ICU_UNITS 3
#define ISO_UNITS 2
#define GEN_UNITS 1

#define ICU_REGION_UNITS (ICU_CAPACITY * ICU_UNITS)
#define ISO_REGION_UNITS (ISO_CAPACITY * ISO_UNITS)
#define GEN_REGION_UNITS (GEN_CAPACITY * GEN_UNITS)

#define TOTAL_UNITS (ICU_REGION_UNITS + ISO_REGION_UNITS + GEN_REGION_UNITS)

#define PAGE_SIZE 2
#define TOTAL_PAGES ((TOTAL_UNITS + PAGE_SIZE - 1) / PAGE_SIZE)

#define MAX_PARTITIONS 64
#define MAX_QUEUE 64
#define MAX_PATIENTS 256

#define LOG_SCHEDULE "logs/schedule_log.txt"
#define LOG_MEMORY "logs/memory_log.txt"

#define TRIAGE_RECORD_MAX 256

#endif
