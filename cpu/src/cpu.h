#ifndef CPU_H_
#define CPU_H_

#include <gestor-cpu.h>

#include <cpu-kernel-dispatch.h>
#include <cpu-kernel-interrupt.h>
#include <cpu-memoria.h>

//Variables Globales

typedef struct {
    uint32_t pid;
    uint32_t pc;
    bool ejecutando;
    pthread_mutex_t mutex;
} contexto_ejecucion_t;

contexto_ejecucion_t contexto_actual;
t_squeue* cola_instrucciones;  // Para comunicación entre hilos
pthread_mutex_t mutex_interrupcion;
bool interrupcion_recibida;

int fd_memoria;
int fd_kernel_dispatch;
int fd_kernel_interrupt;

int identificador_cpu;

t_log* cpu_log;
t_log* cpu_log_debug;
t_config* cpu_config;

char* IP_MEMORIA;
char* PUERTO_MEMORIA;  
char* IP_KERNEL;
char* PUERTO_KERNEL_DISPATCH;
char* PUERTO_KERNEL_INTERRUPT;
int ENTRADAS_TLB;
char* REEMPLAZO_TLB;
int ENTRADAS_CACHE;
char* REEMPLAZO_CACHE;
int RETARDO_CACHE;
char* LOG_LEVEL;

#endif 