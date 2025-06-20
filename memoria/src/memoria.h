#ifndef MEMORIA_H_
#define MEMORIA_H_

#include <gestor-memoria.h>
#include <memoria-kernel.h>
#include <memoria-cpu.h>
#include <memoria-admin.h>
#include "memoria-global.h"


//Variables Globales

t_log* memoria_log;
t_log* memoria_log_debug;
t_config* memoria_config;

int fd_memoria;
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
char* PATH_INSTRUCCIONES;


t_memoria_system* memoria_global = NULL;
uint32_t CANTIDAD_FRAMES;
bool* bitmap_frames; // arreglo de bools: true si está ocupado, false si está libre
#endif 