#ifndef ALLOCATOR_H
#define ALLOCATOR_H

#include <stdio.h>

#include "ipc.h"
#include "patient.h"

void allocator_init(SharedWard *ward);
int allocate_bed(SharedWard *ward, const PatientRecord *patient, const char *strategy, int *out_partition);
void free_bed(SharedWard *ward, int partition_idx);
void print_ward_map(const SharedWard *ward, FILE *out);
void log_fragmentation(const SharedWard *ward, const char *event, int patient_id, const char *bed_type);
int update_paging(SharedWard *ward, const PatientRecord *patient, int partition_idx);

#endif
