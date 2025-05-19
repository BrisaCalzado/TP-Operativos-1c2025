#ifndef GESTOR_IO_H_
#define GESTOR_IO_H_

#include <stdlib.h>
#include <stdio.h>

#include <utils/utils.h>
#include <utils/logging.h>
#include <utils/modulo_config.h>
#include <utils/monitores.h>

#include <commons/log.h>
#include <commons/config.h>

extern int fd_io;
extern int fd_kernel;

extern char* nombre_dispositivo;

extern t_log* io_log;
extern t_log* io_log_debug;
extern t_config* io_config;

extern char* IP_KERNEL; 
extern char* PUERTO_KERNEL;
extern char* LOG_LEVEL;

#endif