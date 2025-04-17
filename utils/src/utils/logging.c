#include <utils/logging.h>

t_log* iniciar_logger(char *nombre_archivo, char *nombre_proceso, bool esta_activo, t_log_level nivel)
{
	t_log* nuevo_logger = log_create (nombre_archivo, nombre_proceso, esta_activo, nivel);

	if( nuevo_logger== NULL){
		perror("Error. El log no fue creado.");
		exit(EXIT_FAILURE);
	}
	
	return nuevo_logger;
}