#ifndef KERNEL_GESTOR_H_
#define KERNEL_GESTOR_H_

#include <stdlib.h>
#include <stdio.h>

#include <utils/utils.h>
#include <utils/logging.h>
#include <utils/modulo_config.h>
#include <utils/monitores.h>

#include <commons/log.h>
#include <commons/config.h>

//Variables Globales

extern t_log* kernel_log;
extern t_log* kernel_log_debug;
extern t_config* kernel_config;

extern t_log* kernel_log_debug;
extern t_config* kernel_config;

extern char* archivo_pseudocodigo;
extern int tamanio_proceso;

extern int fd_io;
extern int fd_memoria;
extern int fd_cpu_dispatch;
extern int fd_cpu_interrupt;
extern int fd_io_listener ;
extern int fd_cpu_dispatch_listener ;
extern int fd_cpu_interrupt_listener ;

extern char* IP_MEMORIA;
extern char* PUERTO_MEMORIA;
extern char* PUERTO_ESCUCHA_DISPATCH;
extern char* PUERTO_ESCUCHA_INTERRUPT;
extern char* PUERTO_ESCUCHA_IO;
extern char* ALGORITMO_CORTO_PLAZO;
extern char* ALGORITMO_INGRESO_A_READY;
extern double ALFA;
extern int ESTIMACION_INICIAL;
extern int TIEMPO_SUSPENSION;
extern char* LOG_LEVEL;

extern t_list* dispositivos_io;

extern t_squeue* cola_new;
extern t_squeue* cola_ready;
extern t_squeue *cola_susp_ready;
extern t_squeue* cola_susp_blocked;
extern t_squeue* cola_blocked;

extern sem_t sem_nuevo_proceso;    
extern sem_t sem_espacio_memoria;  
extern sem_t sem_procesos_en_ready;
extern sem_t sem_cpu_libre;

extern t_list* conexiones_cpu; 
extern pthread_mutex_t mutex_conexiones_cpu;

extern uint32_t tiempo_ejecucion_actual; 
extern t_list* cpus_conectadas;   
extern pthread_mutex_t mutex_cpus; 

extern t_squeue* cola_global_de_pcb;
extern t_squeue* cola_global_bloqueados;

extern int proximo_id_io; 
extern pthread_mutex_t mutex_proximo_id_io; 

#endif