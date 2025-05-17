#ifndef KERNEL_PLANIFICACION_H_
#define KERNEL_PLANIFICACION_H_

#include <gestor-kernel.h>
#include <kernel-pcb.h>
#include <kernel-memoria.h>

typedef enum {
    FIN_INSTRUCCION,     // Terminó su tiempo de CPU
    INTERRUPCION_IO,     // Solicitó operación I/O
    INTERRUPCION_SRT,    // Desalojo por SRT (aunque no aplica para FIFO)
    FIN_PROCESO,         // Ejecutó EXIT
    ERROR_PROCESO        // Ocurrió un error
} t_motivo_devolucion;

//estructura de la respuesta de CPU
typedef struct {
    uint32_t pid;
    uint32_t pc_actualizado;
    t_motivo_devolucion motivo;
} t_respuesta_cpu;

// Largo Plazo - FIFO
void *planificador_largo_plazo_fifo();
bool solicitar_inicio_a_memoria(uint32_t pid, uint32_t tamanio_proceso);
void finalizar_proceso(t_pcb* pcb);
void enviar_finalizacion_a_memoria(uint32_t pid);

//Corto Plazo - FIFO
void *planificador_corto_plazo_fifo();
void enviar_proceso_a_cpu(t_pcb* pcb);
t_respuesta_cpu recibir_respuesta_cpu();
void procesar_respuesta_cpu(t_pcb* pcb, t_respuesta_cpu respuesta);

#endif