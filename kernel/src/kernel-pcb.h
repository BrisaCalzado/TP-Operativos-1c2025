#ifndef KERNEL_PCB_H_
#define KERNEL_PCB_H_

#include <gestor-kernel.h>

typedef struct {
    int pid;                   // Identificador único del proceso
    int program_counter;      // PC: número de instrucción actual
    t_list* metricas_estado;  // ME: lista de conteos por estado
    t_list* metricas_tiempo;   // MT: lista de tiempos por estado
} t_pcb;

typedef struct {
    char* estado;  // "NEW", "READY", etc.
    int veces;     // cuántas veces pasó por este estado
} t_met_estado;

typedef struct {
    char* estado;
    double tiempo_total;  // acumulado en milisegundos o segundos
} t_tiempo_estado; 

// Función para crear un PCB nuevo
t_pcb* crear_pcb(int pid);

// Función para destruirlo cuando termina
//void destruir_pcb(t_pcb* pcb); 

#endif