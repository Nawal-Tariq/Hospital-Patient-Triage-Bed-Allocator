/*
 * ============================================================
 * Project : Hospital Patient Triage & Bed Allocator
 * File    : patient_simulator.c
 * Group   : Group XX
 * Members : Ali Hassan (24F-1234), Sara Khan (24F-5678)
 * Date    : 2026-05-07
 * Purpose : Simulate patient treatment as a process.
 * Compile : gcc -Wall -Wextra -pthread -o patient_simulator patient_simulator.c
 * ============================================================
 */

#include "constants.h"
#include "ipc.h"
#include "utils.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static SharedWard *attach_shared(void) {
    int fd = shm_open(SHM_NAME, O_RDWR, 0660);
    if (fd < 0) {
        perror("shm_open");
        return NULL;
    }
    void *addr = mmap(NULL, sizeof(SharedWard), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (addr == MAP_FAILED) {
        perror("mmap");
        return NULL;
    }
    return (SharedWard *)addr;
}

int main(int argc, char *argv[]) {
    if (argc < 7) {
        fprintf(stderr, "Usage: patient_simulator <id> <name> <priority> <partition> <bed_type> <duration>\n");
        return 1;
    }

    int patient_id = atoi(argv[1]);
    const char *name = argv[2];
    int priority = atoi(argv[3]);
    int partition_idx = atoi(argv[4]);
    const char *bed_type = argv[5];
    int duration = atoi(argv[6]);

    print_header("PATIENT PROCESS");
    print_kv("Patient ID", "%d", patient_id);
    print_kv("Name", "%s", name);
    print_kv("Priority", "%d", priority);

    SharedWard *ward = attach_shared();
    if (ward) {
        if (partition_idx >= 0 && partition_idx < ward->partition_count) {
            BedPartition *p = &ward->partitions[partition_idx];
            print_kv("Bed", "%s", bed_type);
            print_kv("Partition", "%d", partition_idx);
            print_kv("Units", "%d", p->size);
        }
    }

    print_kv("Treatment", "Started");
    print_kv("Duration", "%d sec", duration);
    sleep((unsigned int)duration);

    print_header("TREATMENT COMPLETE");
    print_kv("Patient ID", "%d", patient_id);
    print_kv("Bed", "%s", bed_type);

    int fd = open(FIFO_DISCHARGE, O_WRONLY);
    if (fd >= 0) {
        char msg[32];
        int len = snprintf(msg, sizeof(msg), "%d\n", patient_id);
        write(fd, msg, (size_t)len);
        close(fd);
    } else {
        perror("open discharge fifo");
    }

    if (ward) {
        shm_detach(ward);
    }
    return 0;
}
