#ifndef GESTOR_CPU_H_
#define GESTOR_CPU_H_

#include <stdlib.h>
#include <stdio.h>

#include <utils/utils.h>
#include <utils/logging.h>
#include <utils/modulo_config.h>
#include <utils/monitores.h>

#include <commons/log.h>
#include <commons/config.h>
#include <commons/string.h>

typedef struct {
    uint32_t pid;
    uint32_t pc;
    bool ejecutando;
    pthread_mutex_t mutex;
    char* nombre_archivo;     // para INIT_PROC
    uint32_t tamanio;         // para INIT_PROC
    char* dispositivo;        // para IO
    uint32_t tiempo_io;       // para IO
} contexto_ejecucion_t;

extern contexto_ejecucion_t contexto_actual;
extern t_squeue* cola_instrucciones;  // Para comunicación entre hilos
extern pthread_mutex_t mutex_interrupcion;
extern bool interrupcion_recibida;

extern int fd_memoria;
extern int fd_kernel_dispatch;
extern int fd_kernel_interrupt;

extern int identificador_cpu;

extern t_log* cpu_log;
extern t_log* cpu_log_debug;
extern t_config* cpu_config;

extern sem_t sem_ciclo_instruccion;

extern char* IP_MEMORIA;
extern char* PUERTO_MEMORIA;  
extern char* IP_KERNEL;
extern char* PUERTO_KERNEL_DISPATCH;
extern char* PUERTO_KERNEL_INTERRUPT;
extern int ENTRADAS_TLB;
extern char* REEMPLAZO_TLB;
extern int ENTRADAS_CACHE;
extern char* REEMPLAZO_CACHE;
extern int RETARDO_CACHE;
extern char* LOG_LEVEL;

#endif