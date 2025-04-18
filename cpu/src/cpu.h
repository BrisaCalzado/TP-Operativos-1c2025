#ifndef CPU_H_
#define CPU_H_

#include <stdlib.h>
#include <stdio.h>

#include <utils/utils.h>

#include<commons/log.h>
#include<commons/config.h>
#include <utils/logging.h>
#include <utils/modulo_config.h>

//Variables Globales

int fd_memoria;
int fd_kernel_dispatch;
int fd_kernel_interrupt;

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