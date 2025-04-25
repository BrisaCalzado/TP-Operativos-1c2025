#ifndef KERNEL_ESTADOS_H_
#define KERNEL_ESTADOS_H_

#include <gestor-kernel.h>

enum nombre_estado {   
    NEW,
    READY,
    EXEC,
    EXIT,
    BLOCKED,
    SUSP_READY,
    SUSP_BLOCKED
};
typedef enum nombre_estado t_nombre_estado;

typedef struct {
    t_nombre_estado nombreEstado;
    t_list *listaProcesos;
    //sem_t *semaforoEstado;
    pthread_mutex_t *mutexEstado;   //no sabemos que es :(
} t_estado;

t_estado *crear_estado(t_nombre_estado nombreEstado);
void destruir_estado(t_estado *self); 

#endif