#ifndef IO_H_
#define IO_H_

#include <gestor-io.h>
#include <io-kernel.h>

// Variables Globales

int fd_io;
int fd_kernel;

char* nombre_dispositivo;

t_log* io_log;
t_log* io_log_debug;
t_config* io_config;

char* IP_KERNEL; 
char* PUERTO_KERNEL;
char* LOG_LEVEL;

#endif 