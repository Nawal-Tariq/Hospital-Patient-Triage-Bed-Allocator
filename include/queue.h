#ifndef QUEUE_H
#define QUEUE_H

#include "constants.h"
#include "patient.h"

typedef struct {
    PatientRecord items[MAX_QUEUE];
    int size;
} PriorityQueue;

void queue_init(PriorityQueue *queue);
int queue_is_empty(const PriorityQueue *queue);
int queue_is_full(const PriorityQueue *queue);
int queue_enqueue(PriorityQueue *queue, const PatientRecord *patient);
int queue_dequeue(PriorityQueue *queue, PatientRecord *out_patient);

#endif
