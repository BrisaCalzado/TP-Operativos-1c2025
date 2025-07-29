#ifndef KERNEL_H_
#define KERNEL_H_

#include <gestor-kernel.h>

#include <kernel-memoria.h>
#include <kernel-io.h>
#include <kernel-cpu-dispatch.h>
#include <kernel-cpu-interrupt.h>
#include <kernel-pcb.h>
#include <kernel-planificacion.h>
#include <kernel-syscalls.h>

//Variables Globales

t_log* kernel_log;
t_log* kernel_log_debug;
t_config* kernel_config;

t_squeue* cola_new;
t_squeue* cola_ready;
t_squeue *cola_susp_ready;
t_squeue* cola_susp_blocked;
t_squeue* cola_blocked;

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
double ALFA;
int ESTIMACION_INICIAL;
int TIEMPO_SUSPENSION;
char* LOG_LEVEL;
// PUSIMOS TODOS LOS PUERTOS COMO CHAR, A PESAR DE SER INT para usar la funcion del tp0

sem_t sem_nuevo_proceso;    // Semáforo para notificar llegada de procesos a NEW
sem_t sem_espacio_memoria;  // Semáforo para notificar liberación de memoria
sem_t sem_procesos_en_ready;  // Semáforo para notificar procesos en READY
sem_t sem_cpu_libre;

// estructura de multiples conexiones de cpu 
t_list* conexiones_cpu; // lista global, protegida con mutex
pthread_mutex_t mutex_conexiones_cpu;

// Variables para planificación corto plazo
uint32_t tiempo_ejecucion_actual;   // Tiempo acumulado de ejecución del proceso actual (en ms)

t_list* cpus_conectadas;          // Lista de t_cpu*
pthread_mutex_t mutex_cpus;       // Mutex para la lista de CPUs

t_squeue* cola_global_de_pcb;

int proximo_id_io; 
pthread_mutex_t mutex_proximo_id_io; 

#endif 