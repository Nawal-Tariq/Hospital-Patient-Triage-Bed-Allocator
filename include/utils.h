#ifndef UTILS_H
#define UTILS_H

#include <stddef.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#include "patient.h"

int map_severity_to_priority(int severity);
int compute_care_units(int priority);
const char *bed_type_for_priority(int priority);
int random_duration_for_bed(const char *bed_type);
void format_timestamp(time_t t, char *buffer, size_t size);

void print_header(const char *title);
void print_kv(const char *label, const char *fmt, ...);
const char *strategy_label_for_output(const char *strategy);
void print_patient_info(const PatientRecord *patient);
void print_allocation_info(int patient_id, const char *strategy,
                           const char *bed_type, int partition_id, int units);
void print_process_info(int patient_id, pid_t pid, const char *bed_type, int duration);
void print_discharge_info(int patient_id, const char *bed_type, int partition_id);
void print_metrics(int patients_served, double avg_wait, double avg_turn);

#endif
