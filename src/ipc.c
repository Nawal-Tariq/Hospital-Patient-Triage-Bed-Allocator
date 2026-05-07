/*
 * ============================================================
 * Project : Hospital Patient Triage & Bed Allocator
 * File    : ipc.c
 * Group   : Group XX
 * Members : Ali Hassan (24F-1234), Sara Khan (24F-5678)
 * Date    : 2026-05-07
 * Purpose : Shared memory, FIFO, and semaphore helpers.
 * Compile : gcc -Wall -Wextra -pthread -c ipc.c
 * ============================================================
 */

#include "ipc.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

int shm_create_and_init(SharedWard **ward) {
    int fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0660);
    if (fd < 0) {
        perror("shm_open");
        return -1;
    }
    if (ftruncate(fd, sizeof(SharedWard)) != 0) {
        perror("ftruncate");
        close(fd);
        return -1;
    }
    void *addr = mmap(NULL, sizeof(SharedWard), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (addr == MAP_FAILED) {
        perror("mmap");
        return -1;
    }
    memset(addr, 0, sizeof(SharedWard));
    *ward = (SharedWard *)addr;
    return 0;
}

int shm_attach(SharedWard **ward) {
    int fd = shm_open(SHM_NAME, O_RDWR, 0660);
    if (fd < 0) {
        perror("shm_open");
        return -1;
    }
    void *addr = mmap(NULL, sizeof(SharedWard), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (addr == MAP_FAILED) {
        perror("mmap");
        return -1;
    }
    *ward = (SharedWard *)addr;
    return 0;
}

void shm_detach(SharedWard *ward) {
    if (ward != NULL) {
        munmap(ward, sizeof(SharedWard));
    }
}

int shm_destroy(void) {
    if (shm_unlink(SHM_NAME) != 0) {
        if (errno != ENOENT) {
            perror("shm_unlink");
            return -1;
        }
    }
    return 0;
}

int ensure_fifo(const char *path) {
    if (mkfifo(path, 0660) != 0) {
        if (errno != EEXIST) {
            perror("mkfifo");
            return -1;
        }
    }
    return 0;
}

sem_t *open_named_semaphore(const char *name, unsigned int value, int create) {
    sem_t *sem = SEM_FAILED;
    if (create) {
        sem = sem_open(name, O_CREAT, 0660, value);
    } else {
        sem = sem_open(name, 0);
    }
    if (sem == SEM_FAILED) {
        perror("sem_open");
    }
    return sem;
}

int unlink_named_semaphore(const char *name) {
    if (sem_unlink(name) != 0) {
        if (errno != ENOENT) {
            perror("sem_unlink");
            return -1;
        }
    }
    return 0;
}
