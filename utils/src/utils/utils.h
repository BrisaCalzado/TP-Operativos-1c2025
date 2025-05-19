#ifndef UTILS_H_
#define UTILS_H_

#include <stdlib.h>
#include <stdio.h>
#include<signal.h>
#include <stdbool.h>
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
#include <semaphore.h>

/**
* @brief Imprime un saludo por consola
* @param quien Módulo desde donde se llama a la función
* @return No devuelve nada
*/

typedef enum
{
	MENSAJE,
	PAQUETE,
    HANDSHAKE_IO,
    FIN_IO,
    INICIAR_PROCESO, // Kernel -> Memoria: Solicitud para iniciar proceso
    RESPUESTA_INICIO_PROCESO,  // Kernel -> Memoria: Notificar fin de proceso
    FINALIZAR_PROCESO,
    RESPUESTA_FIN_PROCESO,
    DISPATCH_PROCESO,
    RESPUESTA_DISPATCH,
    HANDSHAKE_CPU,
    OPCODE_OBTENER_INSTRUCCION,
    OPCODE_INSTRUCCION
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

typedef enum {
    FIN_INSTRUCCION,     // Terminó su tiempo de CPU
    INTERRUPCION_IO,     // Solicitó operación I/O
    INTERRUPCION_SRT,    // Desalojo por SRT (aunque no aplica para FIFO)
    FIN_PROCESO,         // Ejecutó EXIT
    ERROR_PROCESO        // Ocurrió un error
} t_motivo_devolucion;

//estructura de la respuesta de CPU
typedef struct {
    uint32_t pid;
    uint32_t pc_actualizado;
    t_motivo_devolucion motivo;
} t_respuesta_cpu;

int crear_conexion(char *ip, char* puerto); // OJOO CHAR
int iniciar_servidor(char* puerto, t_log* un_log, char* msj_server);
int esperar_cliente(int socket_servidor, t_log* un_log, char* msj);
int recibir_operacion(int socket_cliente);

t_buffer* crear_buffer();
void destruir_buffer (t_buffer* un_buffer);
void cargar_info_buffer(t_buffer* un_buffer, void* info, int size_info);
void cargar_int_buffer(t_buffer* un_buffer, int int_value);
void cargar_uint32_buffer(t_buffer* un_buffer, uint32_t un_value);
void cargar_string_buffer(t_buffer* un_buffer, char* un_string);
void* extraer_info_buffer(t_buffer* un_buffer);
int extraer_int_buffer(t_buffer* un_buffer);
uint32_t extraer_uint32_buffer(t_buffer* un_buffer);
char* extraer_string_buffer(t_buffer* un_buffer);
t_paquete* crear_paquete(op_code code_op, t_buffer* un_buffer);
void destruir_paquete(t_paquete* un_paquete);
void* serializar_paquete(t_paquete* un_paquete);
void enviar_paquete(t_paquete* paquete, int conexion);
t_paquete* recibir_paquete(int socket_cliente);


void enviar_handshake_cpu(int conexion, int id_cpu);
void enviar_handshake_io(int conexion, char* nombre_io);


// Monitores ----------------
typedef struct {
    t_queue* cola;
    pthread_mutex_t* mutex;
} t_squeue;

t_squeue* squeue_create(void);
void squeue_destroy(t_squeue* queue);
void squeue_push(t_squeue* queue, void* element);
void* squeue_peek(t_squeue* queue);
void* squeue_pop(t_squeue* queue);
bool squeue_is_empty(t_squeue* queue);
#endif
