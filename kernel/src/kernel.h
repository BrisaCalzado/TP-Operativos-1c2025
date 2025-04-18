#ifndef KERNEL_H_
#define KERNEL_H_

#include <stdlib.h>
#include <stdio.h>

#include <utils/utils.h>

#include <commons/log.h>
#include <commons/config.h>
#include <utils/logging.h>
#include <utils/modulo_config.h>

//Variables Globales

t_log* kernel_log;
t_log* kernel_log_debug;
t_config* kernel_config;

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
int TIEMPO_SUSPENSION;
char* LOG_LEVEL;
// PUSIMOS TODOS LOS PUERTOS COMO CHAR, A PESAR DE SER INT para usar la funcion del tp0


#endif 