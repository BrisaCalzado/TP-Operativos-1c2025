#ifndef UTILS_H_
#define UTILS_H_

#include <stdlib.h>
#include <stdio.h>
#include<signal.h>
#include<unistd.h>
#include<sys/socket.h>
#include<netdb.h>
#include<string.h>
#include<commons/log.h>
#include<commons/config.h>
#include <commons/collections/queue.h>
#include <time.h>
#include <pthread.h>
#include <stdint.h>

/**
* @brief Imprime un saludo por consola
* @param quien Módulo desde donde se llama a la función
* @return No devuelve nada
*/

typedef enum
{
	MENSAJE,
	PAQUETE
    /*HANDSHAKE, 
    RTA_HANDSHAKE, 
    //kernel-memoria
    CREAR_PROCESO_KM, 
    RTA_CREAR_PROCESO_MK
    //cpu memoria
    y asi con todo
    */
}op_code;

typedef struct
{
	int size;
	void* stream;
} t_buffer;

typedef struct
{
	op_code codigo_operacion;
	t_buffer* buffer;
} t_paquete;


int crear_conexion(char *ip, char* puerto); // OJOO CHAR
int iniciar_servidor(char* puerto, t_log* un_log, char* msj_server);
int esperar_cliente(int socket_servidor, t_log* un_log, char* msj);
int recibir_operacion(int socket_cliente);

#endif
