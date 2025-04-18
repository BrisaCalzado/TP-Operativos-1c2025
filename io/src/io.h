#ifndef IO_H_
#define IO_H_

#include <stdlib.h>
#include <stdio.h>

#include <utils/utils.h>

#include<commons/log.h>
#include<commons/config.h>
#include <utils/logging.h>
#include <utils/modulo_config.h>


// Variables Globales

int fd_io;
int fd_kernel;

t_log* io_log;
t_log* io_log_debug;
t_config* io_config;

char* IP_KERNEL; 
char* PUERTO_KERNEL;
char* LOG_LEVEL;

int fd_kernel;

#endif 