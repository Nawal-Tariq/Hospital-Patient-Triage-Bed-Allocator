/*
 * ============================================================
 * Project : Hospital Patient Triage & Bed Allocator
 * File    : scheduler.c
 * Group   : Group XX
 * Members : Ali Hassan (24F-1234), Sara Khan (24F-5678)
 * Date    : 2026-05-07
 * Purpose : Scheduling simulations (FCFS and Priority) with logs.
 * Compile : gcc -Wall -Wextra -pthread -c scheduler.c
 * ============================================================
 */

#include "constants.h"
#include "patient.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

static void format_datetime(time_t t, char *buffer, size_t size) {
    struct tm tm_info;
    localtime_r(&t, &tm_info);
    strftime(buffer, size, "%Y-%m-%d %H:%M:%S", &tm_info);
}

static void write_gantt(FILE *out, const char *label, const PatientRecord *records,
                        const int *order, const int *burst, const time_t *arrivals, int count,
                        time_t base_time, double *avg_wait, double *avg_turn) {
    long current = 0;
    double total_wait = 0.0;
    double total_turn = 0.0;

    fprintf(out, "%s Gantt:\n", label);
    for (int i = 0; i < count; i++) {
        int idx = order[i];
        long arrival = (long)(arrivals[idx] - base_time);
        if (arrival < 0) {
            arrival = 0;
        }
        if (current < arrival) {
            current = arrival;
        }
        long start = current;
        long finish = start + burst[idx];
        long wait = start - arrival;
        long turn = finish - arrival;
        total_wait += (double)wait;
        total_turn += (double)turn;
        fprintf(out, "|P%d(%ld-%ld)", records[idx].patient_id, start, finish);
        current = finish;
    }
    fprintf(out, "|\n");
    if (count > 0) {
        *avg_wait = total_wait / (double)count;
        *avg_turn = total_turn / (double)count;
    } else {
        *avg_wait = 0.0;
        *avg_turn = 0.0;
    }
}

void scheduler_log_simulations(const PatientRecord *records, const int *burst,
                               const time_t *arrivals, int count) {
    FILE *log = fopen(LOG_SCHEDULE, "a");
    if (!log) {
        perror("fopen schedule log");
        return;
    }

    int order_fcfs[MAX_PATIENTS];
    int order_pri[MAX_PATIENTS];
    for (int i = 0; i < count; i++) {
        order_fcfs[i] = i;
        order_pri[i] = i;
    }

    for (int i = 0; i < count; i++) {
        for (int j = i + 1; j < count; j++) {
            if (arrivals[order_fcfs[j]] < arrivals[order_fcfs[i]]) {
                int tmp = order_fcfs[i];
                order_fcfs[i] = order_fcfs[j];
                order_fcfs[j] = tmp;
            }
        }
    }

    for (int i = 0; i < count; i++) {
        for (int j = i + 1; j < count; j++) {
            int a = order_pri[i];
            int b = order_pri[j];
            if (records[b].priority < records[a].priority ||
                (records[b].priority == records[a].priority && arrivals[b] < arrivals[a])) {
                int tmp = order_pri[i];
                order_pri[i] = order_pri[j];
                order_pri[j] = tmp;
            }
        }
    }

    if (count == 0) {
        fprintf(log, "==== Scheduling Simulation (no patients) ====\n\n");
        fclose(log);
        return;
    }

    time_t base_time = arrivals[0];
    for (int i = 1; i < count; i++) {
        if (arrivals[i] < base_time) {
            base_time = arrivals[i];
        }
    }

    char ts[32];
    format_datetime(time(NULL), ts, sizeof(ts));
    fprintf(log, "==== Scheduling Simulation (%s) ====\n", ts);
    char base_ts[32];
    format_datetime(base_time, base_ts, sizeof(base_ts));
    fprintf(log, "Base time (t=0): %s\n", base_ts);
    fprintf(log, "ID  Priority  Arrival(s)  Burst(s)\n");
    for (int i = 0; i < count; i++) {
        fprintf(log, "P%-2d %-8d %-10ld %-8d\n",
                records[i].patient_id,
                records[i].priority,
                (long)(arrivals[i] - base_time),
                burst[i]);
    }

    double avg_wait = 0.0;
    double avg_turn = 0.0;
    write_gantt(log, "FCFS", records, order_fcfs, burst, arrivals, count, base_time, &avg_wait, &avg_turn);
    fprintf(log, "FCFS avg wait=%.2f avg turnaround=%.2f\n", avg_wait, avg_turn);
    write_gantt(log, "PRIORITY", records, order_pri, burst, arrivals, count, base_time, &avg_wait, &avg_turn);
    fprintf(log, "PRIORITY avg wait=%.2f avg turnaround=%.2f\n\n", avg_wait, avg_turn);

    fclose(log);
}
