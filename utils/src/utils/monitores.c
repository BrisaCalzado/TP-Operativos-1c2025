#include<utils/monitores.h>

t_squeue* squeue_create(void) {
    t_squeue* squeue = malloc(sizeof(t_squeue));
    squeue->cola = queue_create();
    squeue->mutex = malloc(sizeof(pthread_mutex_t));
    pthread_mutex_init(squeue->mutex, NULL);
    return squeue;
}

void squeue_destroy(t_squeue* queue) {
    if (queue == NULL) return;
    
    queue_destroy(queue->cola);
    pthread_mutex_destroy(queue->mutex);
    free(queue->mutex);
    free(queue);
}

void squeue_push(t_squeue* queue, void* element) {
    pthread_mutex_lock(queue->mutex);
    queue_push(queue->cola, element);
    pthread_mutex_unlock(queue->mutex);
}

void* squeue_peek(t_squeue* queue) {
    pthread_mutex_lock(queue->mutex);
    void* element = queue_peek(queue->cola);
    pthread_mutex_unlock(queue->mutex);
    return element;
}

void* squeue_pop(t_squeue* queue) {
    pthread_mutex_lock(queue->mutex);
    void* element = queue_pop(queue->cola);
    pthread_mutex_unlock(queue->mutex);
    return element;
}

bool squeue_is_empty(t_squeue* queue) {
    pthread_mutex_lock(queue->mutex);
    bool empty = queue_is_empty(queue->cola);
    pthread_mutex_unlock(queue->mutex);
    return empty;
}

uint32_t squeue_size(t_squeue* queue) {
    if (queue == NULL) return 0;
    
    pthread_mutex_lock(queue->mutex);
    uint32_t size = queue_size(queue->cola);
    pthread_mutex_unlock(queue->mutex);
    
    return size;
}

void* squeue_get(t_squeue* queue, int index) {
    if (queue == NULL || index < 0) return NULL;
    
    pthread_mutex_lock(queue->mutex);
    void* element = list_get(queue->cola->elements, index);
    pthread_mutex_unlock(queue->mutex);
    return element;
}

void* squeue_remove_at(t_squeue* queue, int index) {
    if (queue == NULL || index < 0 || index >= queue_size(queue->cola)) 
        return NULL;
    
    pthread_mutex_lock(queue->mutex);
    void* element = list_remove(queue->cola->elements, index);
    pthread_mutex_unlock(queue->mutex);
    
    return element;
}
