/*
 * ============================================================
 * Project : Hospital Patient Triage & Bed Allocator
 * File    : admissions.c
 * Group   : Group XX
 * Members : Ali Hassan (24F-1234), Sara Khan (24F-5678)
 * Date    : 2026-05-07
 * Purpose : Central admissions manager - IPC, threads, scheduling.
 * Compile : gcc -Wall -Wextra -pthread -o admissions admissions.c
 * ============================================================
 */

#include "allocator.h"
#include "constants.h"
#include "ipc.h"
#include "patient.h"
#include "queue.h"
#include "utils.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

void scheduler_log_simulations(const PatientRecord *records, const int *burst,
                               const time_t *arrivals, int count);

typedef struct {
    int ids[MAX_QUEUE];
    int head;
    int tail;
    int count;
    pthread_mutex_t mutex;
    pthread_cond_t cond;
} DischargeQueue;

static SharedWard *g_ward = NULL;
static volatile sig_atomic_t g_running = 1;
static char g_strategy[16] = "best";

static pthread_mutex_t bed_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t bed_freed_cond = PTHREAD_COND_INITIALIZER;

static pthread_mutex_t queue_mutex = PTHREAD_MUTEX_INITIALIZER;
static sem_t queue_slots;
static sem_t queue_items;
static PriorityQueue patient_queue;

static pthread_mutex_t history_mutex = PTHREAD_MUTEX_INITIALIZER;
static PatientRecord history_records[MAX_PATIENTS];
static time_t history_arrivals[MAX_PATIENTS];
static int history_burst[MAX_PATIENTS];
static time_t history_start[MAX_PATIENTS];
static time_t history_end[MAX_PATIENTS];
static int history_count = 0;

static DischargeQueue discharge_icu;
static DischargeQueue discharge_iso;
static DischargeQueue discharge_gen;

static sem_t *sem_icu = NULL;
static sem_t *sem_iso = NULL;
static int discharge_fd = -1;
static FILE *triage_stream = NULL;
static int triage_fd_rd = -1;
static int triage_fd_wr = -1;
static int use_stdin = 0;

static void log_error(const char *fmt, ...) {
    va_list args;
    fprintf(stderr, "[ERROR] ");
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);
    fprintf(stderr, "\n");
}

static void sigterm_handler(int sig) {
    (void)sig;
    g_running = 0;
}

static void sigchld_handler(int sig) {
    (void)sig;
    int status = 0;
    while (waitpid(-1, &status, WNOHANG) > 0) {
    }
}

static void discharge_queue_init(DischargeQueue *queue) {
    queue->head = 0;
    queue->tail = 0;
    queue->count = 0;
    pthread_mutex_init(&queue->mutex, NULL);
    pthread_cond_init(&queue->cond, NULL);
}

static int discharge_queue_push(DischargeQueue *queue, int patient_id) {
    pthread_mutex_lock(&queue->mutex);
    if (queue->count >= MAX_QUEUE) {
        pthread_mutex_unlock(&queue->mutex);
        return -1;
    }
    queue->ids[queue->tail] = patient_id;
    queue->tail = (queue->tail + 1) % MAX_QUEUE;
    queue->count++;
    pthread_cond_signal(&queue->cond);
    pthread_mutex_unlock(&queue->mutex);
    return 0;
}

static int discharge_queue_pop(DischargeQueue *queue, int *patient_id) {
    pthread_mutex_lock(&queue->mutex);
    while (queue->count == 0 && g_running) {
        pthread_cond_wait(&queue->cond, &queue->mutex);
    }
    if (!g_running) {
        pthread_mutex_unlock(&queue->mutex);
        return -1;
    }
    *patient_id = queue->ids[queue->head];
    queue->head = (queue->head + 1) % MAX_QUEUE;
    queue->count--;
    pthread_mutex_unlock(&queue->mutex);
    return 0;
}

static int find_partition_by_patient(int patient_id) {
    for (int i = 0; i < g_ward->partition_count; i++) {
        if (!g_ward->partitions[i].is_free && g_ward->partitions[i].patient_id == patient_id) {
            return i;
        }
    }
    return -1;
}

static int has_free_partition(const char *bed_type, int required) {
    for (int i = 0; i < g_ward->partition_count; i++) {
        BedPartition *p = &g_ward->partitions[i];
        if (p->is_free && strcmp(p->bed_type, bed_type) == 0 && p->size >= required) {
            return 1;
        }
    }
    return 0;
}

static int history_index_for_patient(int patient_id) {
    for (int i = 0; i < history_count; i++) {
        if (history_records[i].patient_id == patient_id) {
            return i;
        }
    }
    return -1;
}

static int parse_triage_line(const char *line, PatientRecord *patient) {
    char temp[TRIAGE_RECORD_MAX];
    strncpy(temp, line, sizeof(temp));
    temp[sizeof(temp) - 1] = '\0';

    char *name = strtok(temp, "|");
    char *age = strtok(NULL, "|");
    char *severity = strtok(NULL, "|");
    char *priority = strtok(NULL, "|");

    if (!name || !age || !severity || !priority) {
        return -1;
    }

    strncpy(patient->name, name, sizeof(patient->name));
    patient->name[sizeof(patient->name) - 1] = '\0';
    patient->age = atoi(age);
    patient->severity = atoi(severity);
    patient->priority = atoi(priority);
    return 0;
}

static void *receptionist_thread(void *arg) {
    (void)arg;
    char line[TRIAGE_RECORD_MAX];

    while (g_running && fgets(line, sizeof(line), triage_stream) != NULL) {
        line[strcspn(line, "\n")] = '\0';
        PatientRecord patient;
        if (parse_triage_line(line, &patient) != 0) {
            log_error("Invalid triage record: %s", line);
            continue;
        }

        pthread_mutex_lock(&bed_mutex);
        patient.patient_id = ++g_ward->last_patient_id;
        pthread_mutex_unlock(&bed_mutex);

        patient.arrival_time = time(NULL);
        patient.priority = map_severity_to_priority(patient.severity);
        patient.care_units = compute_care_units(patient.priority);

        pthread_mutex_lock(&history_mutex);
        if (history_count < MAX_PATIENTS) {
            history_records[history_count] = patient;
            history_arrivals[history_count] = patient.arrival_time;
            history_burst[history_count] = 0;
            history_start[history_count] = 0;
            history_end[history_count] = 0;
            history_count++;
        }
        pthread_mutex_unlock(&history_mutex);

        int queue_size = 0;
        sem_wait(&queue_slots);
        pthread_mutex_lock(&queue_mutex);
        queue_enqueue(&patient_queue, &patient);
        queue_size = patient_queue.size;
        pthread_mutex_unlock(&queue_mutex);
        sem_post(&queue_items);

        print_patient_info(&patient);
        print_header("QUEUE UPDATE");
        print_kv("Inserted Patient", "%d", patient.patient_id);
        print_kv("Queue Size", "%d", queue_size);
    }
    return NULL;
}

static void *scheduler_thread(void *arg) {
    (void)arg;
    while (g_running) {
        sem_wait(&queue_items);
        if (!g_running) {
            break;
        }
        PatientRecord patient;
        pthread_mutex_lock(&queue_mutex);
        if (queue_dequeue(&patient_queue, &patient) != 0) {
            pthread_mutex_unlock(&queue_mutex);
            continue;
        }
        pthread_mutex_unlock(&queue_mutex);
        sem_post(&queue_slots);

        const char *bed_type = bed_type_for_priority(patient.priority);
        int partition_idx = -1;

        while (g_running) {
            pthread_mutex_lock(&bed_mutex);
            if (!has_free_partition(bed_type, patient.care_units)) {
                pthread_cond_wait(&bed_freed_cond, &bed_mutex);
                pthread_mutex_unlock(&bed_mutex);
                continue;
            }
            pthread_mutex_unlock(&bed_mutex);

            if (strcmp(bed_type, "ICU") == 0) {
                sem_wait(sem_icu);
            } else if (strcmp(bed_type, "ISOLATION") == 0) {
                sem_wait(sem_iso);
            }

            pthread_mutex_lock(&bed_mutex);
            if (allocate_bed(g_ward, &patient, g_strategy, &partition_idx) == 0) {
                g_ward->total_patients_active++;
                g_ward->total_patients_served++;
                int internal_frag = update_paging(g_ward, &patient, partition_idx);
                print_allocation_info(patient.patient_id, g_strategy, bed_type,
                                      partition_idx, patient.care_units);
                log_fragmentation(g_ward, "ALLOCATION", patient.patient_id, bed_type);
                print_ward_map(g_ward, stdout);
                pthread_mutex_unlock(&bed_mutex);

                if (internal_frag > 0) {
                    print_header("PAGING");
                    print_kv("Patient ID", "%d", patient.patient_id);
                    print_kv("Internal Fragmentation", "%d units", internal_frag);
                }

                int duration = random_duration_for_bed(bed_type);
                time_t start_time = time(NULL);
                pthread_mutex_lock(&history_mutex);
                int idx = history_index_for_patient(patient.patient_id);
                if (idx >= 0) {
                    history_burst[idx] = duration;
                    history_start[idx] = start_time;
                }
                pthread_mutex_unlock(&history_mutex);

                pid_t pid = fork();
                if (pid == 0) {
                    char id_buf[16];
                    char prio_buf[8];
                    char part_buf[16];
                    char dur_buf[16];
                    snprintf(id_buf, sizeof(id_buf), "%d", patient.patient_id);
                    snprintf(prio_buf, sizeof(prio_buf), "%d", patient.priority);
                    snprintf(part_buf, sizeof(part_buf), "%d", partition_idx);
                    snprintf(dur_buf, sizeof(dur_buf), "%d", duration);
                    char *args[] = {"./bin/patient_simulator", id_buf, patient.name,
                                    prio_buf, part_buf, (char *)bed_type, dur_buf, NULL};
                    execv(args[0], args);
                    perror("execv");
                    _exit(1);
                } else if (pid > 0) {
                    print_process_info(patient.patient_id, pid, bed_type, duration);
                } else {
                    perror("fork");
                }
                break;
            }
            pthread_mutex_unlock(&bed_mutex);

            if (strcmp(bed_type, "ICU") == 0) {
                sem_post(sem_icu);
            } else if (strcmp(bed_type, "ISOLATION") == 0) {
                sem_post(sem_iso);
            }
        }
    }
    return NULL;
}

static void *discharge_listener_thread(void *arg) {
    (void)arg;
    char buffer[128];

    while (g_running) {
        struct pollfd pfd;
        pfd.fd = discharge_fd;
        pfd.events = POLLIN;
        int ret = poll(&pfd, 1, 500);
        if (ret <= 0) {
            continue;
        }
        if (pfd.revents & POLLIN) {
            ssize_t n = read(discharge_fd, buffer, sizeof(buffer) - 1);
            if (n <= 0) {
                continue;
            }
            buffer[n] = '\0';
            char *token = strtok(buffer, "\n");
            while (token != NULL) {
                int patient_id = atoi(token);
                pthread_mutex_lock(&bed_mutex);
                int idx = find_partition_by_patient(patient_id);
                const char *type = NULL;
                if (idx >= 0) {
                    type = g_ward->partitions[idx].bed_type;
                }
                pthread_mutex_unlock(&bed_mutex);

                if (type != NULL) {
                    if (strcmp(type, "ICU") == 0) {
                        discharge_queue_push(&discharge_icu, patient_id);
                    } else if (strcmp(type, "ISOLATION") == 0) {
                        discharge_queue_push(&discharge_iso, patient_id);
                    } else {
                        discharge_queue_push(&discharge_gen, patient_id);
                    }
                }
                token = strtok(NULL, "\n");
            }
        }
    }
    return NULL;
}

static void *nurse_thread(void *arg) {
    const char *bed_type = (const char *)arg;
    DischargeQueue *queue = &discharge_gen;
    if (strcmp(bed_type, "ICU") == 0) {
        queue = &discharge_icu;
    } else if (strcmp(bed_type, "ISOLATION") == 0) {
        queue = &discharge_iso;
    }

    while (g_running) {
        int patient_id = -1;
        if (discharge_queue_pop(queue, &patient_id) != 0) {
            continue;
        }

        pthread_mutex_lock(&bed_mutex);
        int idx = find_partition_by_patient(patient_id);
        if (idx >= 0) {
            free_bed(g_ward, idx);
            g_ward->total_patients_active--;
        }
        pthread_mutex_unlock(&bed_mutex);

        if (strcmp(bed_type, "ICU") == 0) {
            sem_post(sem_icu);
        } else if (strcmp(bed_type, "ISOLATION") == 0) {
            sem_post(sem_iso);
        }

        pthread_mutex_lock(&history_mutex);
        int hidx = history_index_for_patient(patient_id);
        if (hidx >= 0) {
            history_end[hidx] = time(NULL);
        }
        pthread_mutex_unlock(&history_mutex);

        print_discharge_info(patient_id, bed_type, idx);
        pthread_cond_broadcast(&bed_freed_cond);
    }
    return NULL;
}

static void print_summary(SharedWard *ward) {
    int total_free = 0;
    int total_used = 0;
    for (int i = 0; i < ward->partition_count; i++) {
        if (ward->partitions[i].is_free) {
            total_free += ward->partitions[i].size;
        } else {
            total_used += ward->partitions[i].size;
        }
    }

    print_header("WARD SUMMARY");
    print_kv("Patients Served", "%d", ward->total_patients_served);
    print_kv("Active Patients", "%d", ward->total_patients_active);
    print_kv("Free Units", "%d", total_free);
    print_kv("Used Units", "%d", total_used);
}

static void log_final_metrics(void) {
    pthread_mutex_lock(&history_mutex);
    int count = history_count;
    double total_wait = 0.0;
    double total_turn = 0.0;
    int completed = 0;
    for (int i = 0; i < count; i++) {
        if (history_start[i] != 0 && history_end[i] != 0) {
            double wait = difftime(history_start[i], history_arrivals[i]);
            double turn = difftime(history_end[i], history_arrivals[i]);
            total_wait += wait;
            total_turn += turn;
            completed++;
        }
    }
    if (completed > 0) {
        print_metrics(g_ward->total_patients_served, total_wait / completed, total_turn / completed);
    } else {
        print_metrics(g_ward->total_patients_served, 0.0, 0.0);
    }
    scheduler_log_simulations(history_records, history_burst, history_arrivals, count);
    pthread_mutex_unlock(&history_mutex);
}

static int run_admissions(void) {
    if (shm_attach(&g_ward) != 0) {
        return 1;
    }

    srand((unsigned int)time(NULL) ^ (unsigned int)getpid());

    sem_icu = open_named_semaphore(SEM_ICU_NAME, ICU_CAPACITY, 0);
    sem_iso = open_named_semaphore(SEM_ISO_NAME, ISO_CAPACITY, 0);
    if (sem_icu == SEM_FAILED || sem_iso == SEM_FAILED) {
        return 1;
    }

    discharge_fd = open(FIFO_DISCHARGE, O_RDONLY | O_NONBLOCK);
    if (discharge_fd < 0) {
        perror("open discharge fifo");
        return 1;
    }

    if (use_stdin) {
        triage_stream = stdin;
    } else {
        triage_fd_rd = open(FIFO_TRIAGE, O_RDONLY | O_NONBLOCK);
        if (triage_fd_rd < 0) {
            perror("open triage fifo");
            return 1;
        }
        triage_fd_wr = open(FIFO_TRIAGE, O_WRONLY | O_NONBLOCK);
        if (triage_fd_wr < 0) {
            perror("open triage fifo write");
            return 1;
        }
        int flags = fcntl(triage_fd_rd, F_GETFL, 0);
        if (flags >= 0) {
            fcntl(triage_fd_rd, F_SETFL, flags & ~O_NONBLOCK);
        }
        triage_stream = fdopen(triage_fd_rd, "r");
        if (!triage_stream) {
            perror("fdopen");
            return 1;
        }
    }

    queue_init(&patient_queue);
    sem_init(&queue_slots, 0, MAX_QUEUE);
    sem_init(&queue_items, 0, 0);
    discharge_queue_init(&discharge_icu);
    discharge_queue_init(&discharge_iso);
    discharge_queue_init(&discharge_gen);

    print_header("ADMISSIONS MANAGER STARTED");
    print_kv("Ward Capacity", "ICU=%d, Isolation=%d, General=%d",
             ICU_CAPACITY, ISO_CAPACITY, GEN_CAPACITY);
    print_kv("Allocation Strategy", "%s", strategy_label_for_output(g_strategy));
    print_kv("Triage FIFO", "%s", FIFO_TRIAGE);
    print_kv("Discharge FIFO", "%s", FIFO_DISCHARGE);
    print_kv("Queue Limit", "%d", MAX_QUEUE);

    pthread_t receptionist;
    pthread_t scheduler;
    pthread_t discharge_listener;
    pthread_t nurse_icu;
    pthread_t nurse_iso;
    pthread_t nurse_gen;

    pthread_create(&receptionist, NULL, receptionist_thread, NULL);
    pthread_create(&scheduler, NULL, scheduler_thread, NULL);
    pthread_create(&discharge_listener, NULL, discharge_listener_thread, NULL);
    pthread_create(&nurse_icu, NULL, nurse_thread, "ICU");
    pthread_create(&nurse_iso, NULL, nurse_thread, "ISOLATION");
    pthread_create(&nurse_gen, NULL, nurse_thread, "GENERAL");

    while (g_running) {
        sleep(1);
    }

    sem_post(&queue_items);
    sem_post(&queue_slots);
    pthread_cond_broadcast(&bed_freed_cond);
    pthread_cond_broadcast(&discharge_icu.cond);
    pthread_cond_broadcast(&discharge_iso.cond);
    pthread_cond_broadcast(&discharge_gen.cond);

    pthread_cancel(receptionist);
    pthread_cancel(discharge_listener);
    pthread_cancel(nurse_icu);
    pthread_cancel(nurse_iso);
    pthread_cancel(nurse_gen);
    pthread_cancel(scheduler);

    pthread_join(receptionist, NULL);
    pthread_join(discharge_listener, NULL);
    pthread_join(nurse_icu, NULL);
    pthread_join(nurse_iso, NULL);
    pthread_join(nurse_gen, NULL);
    pthread_join(scheduler, NULL);

    if (!use_stdin && triage_stream) {
        fclose(triage_stream);
        close(triage_fd_wr);
    }
    close(discharge_fd);
    log_final_metrics();
    print_summary(g_ward);
    shm_detach(g_ward);
    return 0;
}

int main(int argc, char *argv[]) {
    struct sigaction sa_term;
    memset(&sa_term, 0, sizeof(sa_term));
    sa_term.sa_handler = sigterm_handler;
    sigaction(SIGTERM, &sa_term, NULL);

    struct sigaction sa_chld;
    memset(&sa_chld, 0, sizeof(sa_chld));
    sa_chld.sa_handler = sigchld_handler;
    sigaction(SIGCHLD, &sa_chld, NULL);

    int run = 0;
    int init = 0;
    int cleanup = 0;
    int summary = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--run") == 0) {
            run = 1;
        } else if (strcmp(argv[i], "--init") == 0) {
            init = 1;
        } else if (strcmp(argv[i], "--cleanup") == 0) {
            cleanup = 1;
        } else if (strcmp(argv[i], "--summary") == 0) {
            summary = 1;
        } else if (strcmp(argv[i], "--strategy") == 0 && i + 1 < argc) {
            strncpy(g_strategy, argv[i + 1], sizeof(g_strategy));
            g_strategy[sizeof(g_strategy) - 1] = '\0';
            i++;
        } else if (strcmp(argv[i], "--stdin") == 0) {
            use_stdin = 1;
        }
    }

    if (init) {
        if (shm_create_and_init(&g_ward) != 0) {
            return 1;
        }
        allocator_init(g_ward);
        shm_detach(g_ward);
        sem_icu = open_named_semaphore(SEM_ICU_NAME, ICU_CAPACITY, 1);
        sem_iso = open_named_semaphore(SEM_ISO_NAME, ISO_CAPACITY, 1);
        if (sem_icu != SEM_FAILED) {
            sem_close(sem_icu);
        }
        if (sem_iso != SEM_FAILED) {
            sem_close(sem_iso);
        }

        FILE *log = fopen(LOG_MEMORY, "w");
        if (log) {
            fclose(log);
        }
        log = fopen(LOG_SCHEDULE, "w");
        if (log) {
            fclose(log);
        }
        printf("Shared memory and semaphores initialized.\n");
        return 0;
    }

    if (summary) {
        if (shm_attach(&g_ward) != 0) {
            return 1;
        }
        print_summary(g_ward);
        shm_detach(g_ward);
        return 0;
    }

    if (cleanup) {
        unlink_named_semaphore(SEM_ICU_NAME);
        unlink_named_semaphore(SEM_ISO_NAME);
        shm_destroy();
        return 0;
    }

    if (run) {
        return run_admissions();
    }

    fprintf(stderr, "Usage: admissions --init|--run|--cleanup|--summary [--strategy best|first|worst] [--stdin]\n");
    return 1;
}
