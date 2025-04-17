#ifndef CPU_H_
#define CPU_H_

#include <stdlib.h>
#include <stdio.h>

#include <utils/utils.h>

#include<commons/log.h>
#include<commons/config.h>

//Variables Globales

t_log* cpu_log;
t_log* cpu_log_debug;
t_config* cpu_config;

char* IP_MEMORIA;
int PUERTO_MEMORIA;   // aca deje los puertos con int, a comaracion de los otros modulos que pusimos char
char* IP_KERNEL;
int PUERTO_KERNEL_DISPATCH;
int PUERTO_KERNEL_INTERRUPT;
int ENTRADAS_TLB;
char* REEMPLAZO_TLB;
int ENTRADAS_CACHE;
char* REEMPLAZO_CACHE;
int RETARDO_CACHE;
char* LOG_LEVEL;

#endif 