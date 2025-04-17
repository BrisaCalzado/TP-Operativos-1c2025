#ifndef LOGGING_H_
#define LOGGING_H_

#include <stdlib.h>
#include<commons/log.h>

t_log* iniciar_logger(char *nombre_archivo, char *nombre_proceso, bool esta_activo, t_log_level nivel);

#endif