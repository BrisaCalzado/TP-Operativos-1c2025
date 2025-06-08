#ifndef MONITORES_H_
#define MONITORES_H_

#include <stdlib.h>
#include <stdint.h>
#include <pthread.h>
#include <stdbool.h>
#include <commons/collections/queue.h> 

typedef struct {
    t_queue* cola;
    pthread_mutex_t* mutex;
} t_squeue;

t_squeue* squeue_create(void);
void squeue_destroy(t_squeue* queue);
void squeue_push(t_squeue* queue, void* element);
void* squeue_peek(t_squeue* queue);
void* squeue_pop(t_squeue* queue);
bool squeue_is_empty(t_squeue* queue);
uint32_t squeue_size(t_squeue* queue);
void* squeue_get(t_squeue* queue, int index);
void* squeue_remove_at(t_squeue* queue, int index);
#endif