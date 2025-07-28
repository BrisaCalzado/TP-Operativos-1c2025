#ifndef KERNEL_PCB_H_
#define KERNEL_PCB_H_

#include <gestor-kernel.h>

typedef enum {
    NEW,
    READY,
    EXEC,
    BLOCKED,
    SUSP_READY,
    SUSP_BLOCKED,
    EXIT
} t_estado;

typedef struct {
    uint32_t pid;                   // Identificador único del proceso
    uint32_t program_counter;      // PC: número de instrucción actual
    t_estado estado_actual;
    uint32_t contador_estados[7]; // Lleva la cuenta de cuántas veces el proceso entró en cada estado. NEW, READY, EXEC, etc.
    uint32_t tiempo_estados[7];   // Acumula el tiempo total (en milisegundos) que el proceso estuvo en cada estado.
    struct timeval tiempo_inicio_estado; // Para calcular tiempo en estado actual
    char * archivo_pseudocodigo;
    uint32_t tamanio_proceso;
    // Campos nuevos para planificación SJF/SRT
    double estimacion_rafaga;      // Estimación actual de la ráfaga de CPU
    double tiempo_ejecutado;      // Para SRT (lleva cuenta del tiempo ya ejecutado)
    uint64_t tiempo_inicio_dispatch; 
    double estimacion_rafaga_al_dispatch;
    pthread_mutex_t mutex;      // mutex para proteger los estados para no leer uno que se este modificando por ej
} t_pcb;

t_pcb* crear_pcb(uint32_t pid, char* archivo_pseudocodigo, uint32_t tamanio_proceso);

void destruir_pcb(t_pcb* pcb);

void pcb_cambio_estado(t_pcb* pcb, t_estado nuevo_estado);

void mostrar_metricas_pcb(t_pcb* pcb);

const char* estado_a_string(t_estado estado);


// no sabia donde ponerlos y aca no tira error :)
typedef struct {
    uint32_t id_cpu;
    t_pcb* proceso_actual;
    int fd_dispatch;
    int fd_interrupt;
    pthread_mutex_t mutex;
} t_cpu;

typedef struct {
    t_pcb* pcb;
    t_cpu* cpu;
} t_args_respuesta;

#endif