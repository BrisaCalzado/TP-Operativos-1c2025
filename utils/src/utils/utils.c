#include <utils/utils.h>

/*void saludar(char* quien) {
    printf("Hola desde %s!!\n", quien);
}*/

t_log* iniciar_logger(char *nombre_archivo, char *nombre_proceso, bool esta_activo, t_log_level nivel)
{
	t_log* nuevo_logger = log_create (nombre_archivo, nombre_proceso, esta_activo, nivel);

	if( nuevo_logger== NULL){
		perror("Error. El log no fue creado.");
		exit(EXIT_FAILURE);
	}
	
	return nuevo_logger;
}

t_config* iniciar_config(char* path)
{
	t_config* nuevo_config = config_create(path);
	if(nuevo_config== NULL){
		perror("¡No se pudo crear el config!");
		exit(EXIT_FAILURE);
	}
	

	return nuevo_config;
}


int crear_conexion(char *ip, char* puerto) //pusimos el puerto como char a pesar de que en las consignas del TP dice que es un int. porque getaddrinfo usa char :)
{
	struct addrinfo hints;
	struct addrinfo *server_info;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;

	getaddrinfo(ip, puerto, &hints, &server_info);

	// Ahora vamos a crear el socket.
	int socket_cliente = socket(server_info->ai_family,
                         server_info->ai_socktype,
                         server_info->ai_protocol);

	// Ahora que tenemos el socket, vamos a conectarlo
	connect(socket_cliente, server_info->ai_addr, server_info->ai_addrlen);

	freeaddrinfo(server_info);

	return socket_cliente;
}

int iniciar_servidor(char* puerto, t_log* un_log, char* msj_server)
{
	int socket_servidor;

	struct addrinfo hints, *servinfo;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;

	getaddrinfo(NULL, puerto, &hints, &servinfo);

	// Creamos el socket de escucha del servidor
	socket_servidor = socket(servinfo->ai_family,
                         servinfo->ai_socktype,
                         servinfo->ai_protocol);

	// Asociamos el socket a un puerto
	bind(socket_servidor, servinfo->ai_addr, servinfo->ai_addrlen);

	// Escuchamos las conexiones entrantes
	listen(socket_servidor, SOMAXCONN);


	freeaddrinfo(servinfo);
	log_trace(un_log, "SERVER: %s", msj_server);

	return socket_servidor;
}

int esperar_cliente(int socket_servidor, t_log* un_log)
{
	// Aceptamos un nuevo cliente
	int socket_cliente = accept(socket_servidor, NULL, NULL);
	log_info(un_log, "Se conecto un cliente!");

	return socket_cliente;
}

int recibir_operacion(int socket_cliente)
{
	int cod_op;
	if(recv(socket_cliente, &cod_op, sizeof(int), MSG_WAITALL) > 0)
		return cod_op;
	else
	{
		close(socket_cliente);
		return -1;
	}
}
