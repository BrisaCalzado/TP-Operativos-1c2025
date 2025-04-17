#ifndef MEMORIA_H_
#define MEMORIA_H_

#include <stdlib.h>
#include <stdio.h>

#include <utils/utils.h>
#include <utils/logging.h>
#include <utils/modulo_config.h>

#include<commons/log.h>
#include<commons/config.h>

//Variables Globales

t_log* memoria_log;
t_log* memoria_log_debug;
t_config* memoria_config;

int fd_memoria;
int fd_io;
int fd_cpu;
int fd_kernel;

char* PUERTO_ESCUCHA;
int TAM_MEMORIA;
int TAM_PAGINA;
int ENTRADAS_POR_TABLA;
int CANTIDAD_NIVELES;
int RETARDO_MEMORIA;
char* PATH_SWAPFILE;
int RETARDO_SWAP;
char* LOG_LEVEL;
char* DUMP_PATH;



#endif 