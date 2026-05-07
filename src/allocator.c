/*
 * ============================================================
 * Project : Hospital Patient Triage & Bed Allocator
 * File    : allocator.c
 * Group   : Group XX
 * Members : Ali Hassan (24F-1234), Sara Khan (24F-5678)
 * Date    : 2026-05-07
 * Purpose : Bed allocation algorithms, coalescing, fragmentation.
 * Compile : gcc -Wall -Wextra -pthread -c allocator.c
 * ============================================================
 */

#include "allocator.h"
#include "utils.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

static void format_datetime(time_t t, char *buffer, size_t size) {
    struct tm tm_info;
    localtime_r(&t, &tm_info);
    strftime(buffer, size, "%Y-%m-%d %H:%M:%S", &tm_info);
}

static const char *bed_type_for_priority_local(int priority) {
    if (priority <= 2) {
        return "ICU";
    }
    if (priority == 3) {
        return "ISOLATION";
    }
    return "GENERAL";
}

void allocator_init(SharedWard *ward) {
    ward->partition_count = 3;
    ward->partitions[0].partition_id = 0;
    ward->partitions[0].start_unit = 0;
    ward->partitions[0].size = ICU_REGION_UNITS;
    ward->partitions[0].is_free = 1;
    ward->partitions[0].patient_id = -1;
    strncpy(ward->partitions[0].bed_type, "ICU", sizeof(ward->partitions[0].bed_type));

    ward->partitions[1].partition_id = 1;
    ward->partitions[1].start_unit = ICU_REGION_UNITS;
    ward->partitions[1].size = ISO_REGION_UNITS;
    ward->partitions[1].is_free = 1;
    ward->partitions[1].patient_id = -1;
    strncpy(ward->partitions[1].bed_type, "ISOLATION", sizeof(ward->partitions[1].bed_type));

    ward->partitions[2].partition_id = 2;
    ward->partitions[2].start_unit = ICU_REGION_UNITS + ISO_REGION_UNITS;
    ward->partitions[2].size = GEN_REGION_UNITS;
    ward->partitions[2].is_free = 1;
    ward->partitions[2].patient_id = -1;
    strncpy(ward->partitions[2].bed_type, "GENERAL", sizeof(ward->partitions[2].bed_type));

    for (int i = 0; i < TOTAL_UNITS; i++) {
        ward->unit_owner[i] = -1;
    }
    for (int i = 0; i < TOTAL_PAGES; i++) {
        ward->page_table[i] = -1;
    }

    ward->total_patients_served = 0;
    ward->total_patients_active = 0;
    ward->last_patient_id = 0;
}

static void refresh_partition_ids(SharedWard *ward) {
    for (int i = 0; i < ward->partition_count; i++) {
        ward->partitions[i].partition_id = i;
    }
}

static int matches_bed_type(const BedPartition *partition, const char *bed_type) {
    return strcmp(partition->bed_type, bed_type) == 0;
}

int allocate_bed(SharedWard *ward, const PatientRecord *patient, const char *strategy, int *out_partition) {
    const char *bed_type = bed_type_for_priority_local(patient->priority);
    int required = patient->care_units;
    int candidate = -1;

    for (int i = 0; i < ward->partition_count; i++) {
        BedPartition *p = &ward->partitions[i];
        if (!p->is_free || !matches_bed_type(p, bed_type) || p->size < required) {
            continue;
        }

        if (strcmp(strategy, "first") == 0) {
            candidate = i;
            break;
        }
        if (strcmp(strategy, "worst") == 0) {
            if (candidate == -1 || p->size > ward->partitions[candidate].size) {
                candidate = i;
            }
        } else {
            if (candidate == -1 || p->size < ward->partitions[candidate].size) {
                candidate = i;
            }
        }
    }

    if (candidate == -1) {
        return -1;
    }

    BedPartition *target = &ward->partitions[candidate];
    if (target->size > required && ward->partition_count < MAX_PARTITIONS) {
        BedPartition remainder = *target;
        remainder.start_unit = target->start_unit + required;
        remainder.size = target->size - required;
        remainder.is_free = 1;
        remainder.patient_id = -1;

        for (int i = ward->partition_count; i > candidate + 1; i--) {
            ward->partitions[i] = ward->partitions[i - 1];
        }
        ward->partitions[candidate + 1] = remainder;
        ward->partition_count++;

        target->size = required;
    }

    target->is_free = 0;
    target->patient_id = patient->patient_id;
    for (int u = target->start_unit; u < target->start_unit + target->size; u++) {
        ward->unit_owner[u] = patient->patient_id;
    }

    refresh_partition_ids(ward);
    *out_partition = candidate;
    return 0;
}

static void coalesce_free(SharedWard *ward, int index) {
    if (index < 0 || index >= ward->partition_count) {
        return;
    }

    int merged = 1;
    while (merged) {
        merged = 0;
        if (index > 0) {
            BedPartition *left = &ward->partitions[index - 1];
            BedPartition *curr = &ward->partitions[index];
            if (left->is_free && curr->is_free && matches_bed_type(left, curr->bed_type)) {
                left->size += curr->size;
                for (int i = index; i < ward->partition_count - 1; i++) {
                    ward->partitions[i] = ward->partitions[i + 1];
                }
                ward->partition_count--;
                index -= 1;
                merged = 1;
                continue;
            }
        }
        if (index < ward->partition_count - 1) {
            BedPartition *curr = &ward->partitions[index];
            BedPartition *right = &ward->partitions[index + 1];
            if (right->is_free && curr->is_free && matches_bed_type(right, curr->bed_type)) {
                curr->size += right->size;
                for (int i = index + 1; i < ward->partition_count - 1; i++) {
                    ward->partitions[i] = ward->partitions[i + 1];
                }
                ward->partition_count--;
                merged = 1;
                continue;
            }
        }
    }
    refresh_partition_ids(ward);
}

void free_bed(SharedWard *ward, int partition_idx) {
    if (partition_idx < 0 || partition_idx >= ward->partition_count) {
        return;
    }
    BedPartition *p = &ward->partitions[partition_idx];
    if (p->is_free) {
        return;
    }

    print_header("COALESCING");
    print_kv("Stage", "Before free/merge");
    print_ward_map(ward, stdout);

    int patient_id = p->patient_id;
    p->is_free = 1;
    p->patient_id = -1;
    for (int u = p->start_unit; u < p->start_unit + p->size; u++) {
        ward->unit_owner[u] = -1;
    }

    for (int i = 0; i < TOTAL_PAGES; i++) {
        if (ward->page_table[i] == patient_id) {
            ward->page_table[i] = -1;
        }
    }

    coalesce_free(ward, partition_idx);

    print_kv("Stage", "After free/merge");
    print_ward_map(ward, stdout);
    log_fragmentation(ward, "FREE", patient_id, p->bed_type);
}

void print_ward_map(const SharedWard *ward, FILE *out) {
    const char *types[] = {"ICU", "ISOLATION", "GENERAL"};
    fprintf(out, "WARD MEMORY MAP\n");
    fprintf(out, "--------------------------------------------------\n");
    for (int t = 0; t < 3; t++) {
        int printed = 0;
        fprintf(out, "%s:\n", types[t]);
        for (int i = 0; i < ward->partition_count; i++) {
            const BedPartition *p = &ward->partitions[i];
            if (strcmp(p->bed_type, types[t]) != 0) {
                continue;
            }
            int start = p->start_unit;
            int end = p->start_unit + p->size - 1;
            if (p->is_free) {
                fprintf(out, "[%d-%d FREE] ", start, end);
            } else {
                fprintf(out, "[%d-%d OCCUPIED P%d] ", start, end, p->patient_id);
            }
            printed = 1;
        }
        if (!printed) {
            fprintf(out, "none");
        }
        fprintf(out, "\n\n");
    }
    fprintf(out, "--------------------------------------------------\n");
}

static void fragmentation_stats(const SharedWard *ward, int *total_free, int *largest_free) {
    int total = 0;
    int largest = 0;
    for (int i = 0; i < ward->partition_count; i++) {
        const BedPartition *p = &ward->partitions[i];
        if (p->is_free) {
            total += p->size;
            if (p->size > largest) {
                largest = p->size;
            }
        }
    }
    *total_free = total;
    *largest_free = largest;
}

void log_fragmentation(const SharedWard *ward, const char *event, int patient_id, const char *bed_type) {
    int total_free = 0;
    int largest_free = 0;
    fragmentation_stats(ward, &total_free, &largest_free);
    double external = 0.0;
    if (total_free > 0) {
        external = (1.0 - ((double)largest_free / (double)total_free)) * 100.0;
    }

    FILE *log = fopen(LOG_MEMORY, "a");
    if (!log) {
        perror("fopen memory log");
        return;
    }
    time_t now = time(NULL);
    char ts[32];
    format_datetime(now, ts, sizeof(ts));
    fprintf(log, "[%s]\n", ts);
    fprintf(log, "EVENT         : %s\n", event);
    fprintf(log, "PATIENT ID    : %d\n", patient_id);
    fprintf(log, "BED TYPE      : %s\n", bed_type);
    fprintf(log, "FREE UNITS    : %d\n", total_free);
    fprintf(log, "LARGEST BLOCK : %d\n", largest_free);
    fprintf(log, "EXTERNAL FRAG : %.2f%%\n", external);
    fprintf(log, "--------------------------------------------------\n");
    fclose(log);

    print_header("FRAGMENTATION REPORT");
    print_kv("Total Free Units", "%d", total_free);
    print_kv("Largest Free Block", "%d", largest_free);
    print_kv("External Fragmentation", "%.2f%%", external);
}

int update_paging(SharedWard *ward, const PatientRecord *patient, int partition_idx) {
    BedPartition *p = &ward->partitions[partition_idx];
    int start_page = p->start_unit / PAGE_SIZE;
    int end_unit = p->start_unit + p->size - 1;
    int end_page = end_unit / PAGE_SIZE;

    for (int page = start_page; page <= end_page; page++) {
        ward->page_table[page] = patient->patient_id;
    }

    int remainder = patient->care_units % PAGE_SIZE;
    if (remainder == 0) {
        return 0;
    }
    return PAGE_SIZE - remainder;
}
