#include <utils/utils.h>


int crear_conexion(char *ip, char* puerto) //pusimos el puerto como char a pesar de que en las consignas del TP dice que es un int. porque getaddrinfo usa char :)
{
	struct addrinfo hints;
	struct addrinfo *server_info;
	int err;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;

	
	err = getaddrinfo(ip, puerto, &hints, &server_info);
	//si falla el getaddrinfo
	if (err != 0) {
		perror("getaddrinfo");
		exit(EXIT_FAILURE);
	}

	// Ahora vamos a crear el socket.
	int socket_cliente = socket(server_info->ai_family,
                         server_info->ai_socktype,
                         server_info->ai_protocol);
	//en caso de que falle la creacion del socket					
	if (socket_cliente == -1) {
		perror("socket");
		freeaddrinfo(server_info);
		exit(EXIT_FAILURE);
		}
	// Conexion de socket

	err = connect(socket_cliente, server_info->ai_addr, server_info->ai_addrlen);

	if (err == -1) {
		perror("connect");
		freeaddrinfo(server_info);
		close(socket_cliente);
		exit(EXIT_FAILURE);
	}

	freeaddrinfo(server_info);

	return socket_cliente;
}

int iniciar_servidor(char* puerto, t_log* log, char* msj_server)
{
	int socket_servidor;
	struct addrinfo hints, *servinfo;
	int err;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;

	err= getaddrinfo(NULL, puerto, &hints, &servinfo);

	// Creamos el socket de escucha del servidor
	socket_servidor = socket(servinfo->ai_family,
                         servinfo->ai_socktype,
                         servinfo->ai_protocol);

	// Para problema "Address already in use" en reinicios rápidos (TP0)
	int opt = 1;
	
	setsockopt(socket_servidor, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
	// Asociamos el socket a un puerto
	err = bind(socket_servidor, servinfo->ai_addr, servinfo->ai_addrlen);

	if (err == -1) {
		perror("bind");
		freeaddrinfo(servinfo);
		close(socket_servidor);
		exit(EXIT_FAILURE);
	}

	// Escuchamos las conexiones entrantes
	err= listen(socket_servidor, SOMAXCONN);
	if (err == -1) {
		perror("listen");
		freeaddrinfo(servinfo);
		close(socket_servidor);
		exit(EXIT_FAILURE);
	}


	freeaddrinfo(servinfo);
	log_info(log, "SERVER: %s", msj_server);

	return socket_servidor;
}

int esperar_cliente(int socket_servidor, t_log* log, char* msj)
{
	int socket_cliente = accept(socket_servidor, NULL, NULL);
	log_info(log, "Se conecto un cliente: %s!", msj);

	if (socket_cliente == -1) {
		perror("accept");
		return -1;
	}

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
