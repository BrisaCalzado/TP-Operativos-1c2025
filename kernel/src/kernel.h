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




#endif 