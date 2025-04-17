#ifndef IO_H_
#define IO_H_

#include <stdlib.h>
#include <stdio.h>

#include <utils/utils.h>

#include<commons/log.h>
#include<commons/config.h>


// Variables Globales

t_log* io_logger;
t_log* io_log_debug;
t_config* io_config;

char* IP_KERNEL; 
int PUERTO_KERNEL;
char* LOG_LEVEL;

#endif 