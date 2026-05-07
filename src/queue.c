/*
 * ============================================================
 * Project : Hospital Patient Triage & Bed Allocator
 * File    : queue.c
 * Group   : Group XX
 * Members : Ali Hassan (24F-1234), Sara Khan (24F-5678)
 * Date    : 2026-05-07
 * Purpose : Priority queue implementation for waiting patients.
 * Compile : gcc -Wall -Wextra -pthread -c queue.c
 * ============================================================
 */

#include "queue.h"

void queue_init(PriorityQueue *queue) {
    queue->size = 0;
}

int queue_is_empty(const PriorityQueue *queue) {
    return queue->size == 0;
}

int queue_is_full(const PriorityQueue *queue) {
    return queue->size >= MAX_QUEUE;
}

int queue_enqueue(PriorityQueue *queue, const PatientRecord *patient) {
    if (queue_is_full(queue)) {
        return -1;
    }

    int i = queue->size;
    while (i > 0) {
        PatientRecord *prev = &queue->items[i - 1];
        if (patient->priority < prev->priority ||
            (patient->priority == prev->priority && patient->arrival_time < prev->arrival_time)) {
            queue->items[i] = queue->items[i - 1];
            i--;
        } else {
            break;
        }
    }
    queue->items[i] = *patient;
    queue->size++;
    return 0;
}

int queue_dequeue(PriorityQueue *queue, PatientRecord *out_patient) {
    if (queue_is_empty(queue)) {
        return -1;
    }
    *out_patient = queue->items[0];
    for (int i = 1; i < queue->size; i++) {
        queue->items[i - 1] = queue->items[i];
    }
    queue->size--;
    return 0;
}
