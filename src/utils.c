/*
 * ============================================================
 * Project : Hospital Patient Triage & Bed Allocator
 * File    : utils.c
 * Group   : Group XX
 * Members : Ali Hassan (24F-1234), Sara Khan (24F-5678)
 * Date    : 2026-05-07
 * Purpose : Utility helpers for triage, timing, and ranges.
 * Compile : gcc -Wall -Wextra -pthread -c utils.c
 * ============================================================
 */

#include "utils.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

int map_severity_to_priority(int severity) {
    if (severity >= 9) {
        return 1;
    }
    if (severity >= 7) {
        return 2;
    }
    if (severity >= 5) {
        return 3;
    }
    if (severity >= 3) {
        return 4;
    }
    return 5;
}

int compute_care_units(int priority) {
    if (priority <= 2) {
        return 3;
    }
    if (priority == 3) {
        return 2;
    }
    return 1;
}

const char *bed_type_for_priority(int priority) {
    if (priority <= 2) {
        return "ICU";
    }
    if (priority == 3) {
        return "ISOLATION";
    }
    return "GENERAL";
}

int random_duration_for_bed(const char *bed_type) {
    int min = 2;
    int max = 8;
    if (strcmp(bed_type, "ICU") == 0) {
        min = 5;
        max = 15;
    } else if (strcmp(bed_type, "ISOLATION") == 0) {
        min = 3;
        max = 10;
    }

    if (max <= min) {
        return min;
    }

    int range = max - min + 1;
    return min + (rand() % range);
}

void format_timestamp(time_t t, char *buffer, size_t size) {
    struct tm tm_info;
    localtime_r(&t, &tm_info);
    strftime(buffer, size, "%Y-%m-%d %H:%M:%S", &tm_info);
}

const char *strategy_label_for_output(const char *strategy) {
    if (strcmp(strategy, "first") == 0) {
        return "FIRST-FIT";
    }
    if (strcmp(strategy, "worst") == 0) {
        return "WORST-FIT";
    }
    return "BEST-FIT";
}

void print_header(const char *title) {
    printf("\n==================================================\n");
    printf("[%s]\n", title);
    printf("==================================================\n");
}

void print_kv(const char *label, const char *fmt, ...) {
    printf("%-18s: ", label);
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
    printf("\n");
}

void print_patient_info(const PatientRecord *patient) {
    char ts[32];
    format_timestamp(patient->arrival_time, ts, sizeof(ts));
    print_header("NEW PATIENT ARRIVAL");
    print_kv("Patient ID", "%d", patient->patient_id);
    print_kv("Name", "%s", patient->name);
    print_kv("Age", "%d", patient->age);
    print_kv("Severity", "%d", patient->severity);
    print_kv("Priority", "%d", patient->priority);
    print_kv("Required Units", "%d", patient->care_units);
    print_kv("Arrival Time", "%s", ts);
}

void print_allocation_info(int patient_id, const char *strategy,
                           const char *bed_type, int partition_id, int units) {
    print_header("BED ALLOCATION");
    print_kv("Strategy Used", "%s", strategy_label_for_output(strategy));
    print_kv("Patient ID", "%d", patient_id);
    print_kv("Selected Bed", "%s", bed_type);
    print_kv("Partition ID", "%d", partition_id);
    print_kv("Units Allocated", "%d", units);
}

void print_process_info(int patient_id, pid_t pid, const char *bed_type, int duration) {
    print_header("PATIENT PROCESS");
    print_kv("Patient ID", "%d", patient_id);
    print_kv("PID", "%d", pid);
    print_kv("Treatment Bed", "%s", bed_type);
    print_kv("Duration", "%d sec", duration);
}

void print_discharge_info(int patient_id, const char *bed_type, int partition_id) {
    print_header("DISCHARGE");
    print_kv("Patient ID", "%d", patient_id);
    print_kv("Bed Freed", "%s", bed_type);
    print_kv("Partition", "%d", partition_id);
}

void print_metrics(int patients_served, double avg_wait, double avg_turn) {
    print_header("HOSPITAL SHUTDOWN");
    print_kv("Patients Served", "%d", patients_served);
    print_kv("Average Wait", "%.2f sec", avg_wait);
    print_kv("Average Turnaround", "%.2f sec", avg_turn);
}
