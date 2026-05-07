#ifndef IPC_H
#define IPC_H

#include <semaphore.h>

#include "constants.h"
#include "patient.h"

typedef struct {
    BedPartition partitions[MAX_PARTITIONS];
    int partition_count;
    int unit_owner[TOTAL_UNITS];
    int page_table[TOTAL_PAGES];
    int total_patients_served;
    int total_patients_active;
    int last_patient_id;
} SharedWard;

int shm_create_and_init(SharedWard **ward);
int shm_attach(SharedWard **ward);
void shm_detach(SharedWard *ward);
int shm_destroy(void);

int ensure_fifo(const char *path);
sem_t *open_named_semaphore(const char *name, unsigned int value, int create);
int unlink_named_semaphore(const char *name);

#endif
