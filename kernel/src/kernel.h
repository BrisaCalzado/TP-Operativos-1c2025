#ifndef KERNEL_H_
#define KERNEL_H_

#include <gestor-kernel.h>

#include <kernel-memoria.h>
#include <kernel-io.h>
#include <kernel-cpu-dispatch.h>
#include <kernel-cpu-interrupt.h>
#include <kernel-pcb.h>

//Variables Globales

t_log* kernel_log;
t_log* kernel_log_debug;
t_config* kernel_config;

t_queue* cola_new;
t_queue* cola_ready;

char* archivo_pseudocodigo;
int tamanio_proceso;

int fd_io;
int fd_memoria;
int fd_cpu_dispatch;
int fd_cpu_interrupt;
int fd_io_listener ;
int fd_cpu_dispatch_listener ;
int fd_cpu_interrupt_listener ;

char* IP_MEMORIA;
char* PUERTO_MEMORIA;
char* PUERTO_ESCUCHA_DISPATCH;
char* PUERTO_ESCUCHA_INTERRUPT;
char* PUERTO_ESCUCHA_IO;
char* ALGORITMO_CORTO_PLAZO;
char* ALGORITMO_INGRESO_A_READY;
int ALFA;
int ESTIMACION_INICIAL;
int TIEMPO_SUSPENSION;
char* LOG_LEVEL;
// PUSIMOS TODOS LOS PUERTOS COMO CHAR, A PESAR DE SER INT para usar la funcion del tp0

t_list* dispositivos_io;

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
// no se si tambien tengo que ponerlos en el gestor

#endif 