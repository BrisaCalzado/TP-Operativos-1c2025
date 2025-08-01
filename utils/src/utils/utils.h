#ifndef UTILS_H_
#define UTILS_H_

#include<stdlib.h>
#include<stdio.h>
#include<signal.h>
#include<stdbool.h>
#include<unistd.h>
#include<sys/socket.h>
#include<netdb.h>
#include<string.h>
#include<commons/log.h>
#include<commons/config.h>
#include<commons/collections/queue.h>
#include<time.h>
#include<pthread.h>
#include<stdint.h>
#include<semaphore.h>
#include <math.h>
#include <sys/time.h>
#include <fcntl.h>

typedef enum {
	MENSAJE = 0,
	PAQUETE,
    HANDSHAKE_IO,
    FIN_IO,
    INICIAR_PROCESO, // Kernel -> Memoria: Solicitud para iniciar proceso
    RESPUESTA_INICIO_PROCESO,  // Kernel -> Memoria: Notificar fin de proceso
    FINALIZAR_PROCESO,
    DESUSPENDER_PROCESO,
    RESPUESTA_DESUSPENDER_PROCESO,  
    RESPUESTA_FIN_PROCESO,
    DISPATCH_PROCESO,
    RESPUESTA_DISPATCH,
    HANDSHAKE_CPU,
    HANDSHAKE_KERNEL,
    OPCODE_OBTENER_INSTRUCCION, //2.MEM-CPU 14
    OPCODE_INSTRUCCION,  //RTA OBT INSTRUCCION
    OPCODE_OBTENER_CONFIG_PAG, //1.MEM-CPU 16
    OPCODE_OBTENER_MARCO,       //3.MEM-CPU 17
    OPCODE_OBTENER_MARCO_RESPUESTA, //RTA OBT MARCO
    OPCODE_WRITE,
    OPCODE_READ, //EX LEER MEMORIA
    OPCODE_VALOR_MEMORIA,
    OPCODE_LEER_PAGINA, //4.MEM-CPU 22
    OPCODE_VALOR_PAGINA, //RTA DEL LEER PAG 23
    OPCODE_ACTUALIZAR_PAGINA,
    RESPUESTA_ACTUALIZAR_PAGINA,
    INTERRUPCION_CPU,
    SUSPENSION_PROCESO,
    RESPUESTA_SUSPENSION,
    DUMP_MEMORY,
    DUMP_MEMORY_OK
}op_code;

typedef struct {
	int size;
	void* stream; //puntero al bloque de memoria donde están los datos serializados (pid, duración, etc.).
    //uint32_t offset; // inicializado en 0, necesitamos esto?
} t_buffer;

typedef struct {
	op_code codigo_operacion;
	t_buffer* buffer;
} t_paquete;

typedef enum {
    INTERRUPCION_IO,     // Solicitó operación I/O
    INTERRUPCION_SRT,    // Desalojo por SRT (aunque no aplica para FIFO)
    FIN_PROCESO,         // Ejecutó EXIT
    ERROR_PROCESO,       // Ocurrió un error
    SYS_DUMP_MEMORY,     //devoluciòn por sys
    SYS_INIT_PROC        //devoluciòn por sys
} t_motivo_devolucion;

//estructura de la respuesta de CPU
typedef struct {
    uint32_t pid;
    uint32_t pc_actualizado;
    t_motivo_devolucion motivo;
    uint32_t rafaga_ejecutada;
    char* archivo; //prueba 11/7   debe ser char*
    uint32_t tamanio; //prueba 11/7
    char* dispositivo; //prueba 11/7
    uint32_t tiempo; //prueba 11/7
} t_respuesta_cpu;

int crear_conexion(char *ip, char* puerto); // OJOO CHAR
int iniciar_servidor(char* puerto, t_log* un_log, char* msj_server);
int esperar_cliente(int socket_servidor, t_log* un_log, char* msj);
int enviar_codigo(int socket, int codigo);
int recibir_operacion(int socket_cliente);

t_buffer* crear_buffer();
void destruir_buffer (t_buffer* un_buffer);
void cargar_info_buffer(t_buffer* un_buffer, void* info, int size_info);
void cargar_bytes_buffer(t_buffer* un_buffer, void* bytes, uint32_t tamanio);
void cargar_int_buffer(t_buffer* un_buffer, int int_value);
void cargar_uint32_buffer(t_buffer* un_buffer, uint32_t un_value);
void cargar_string_buffer(t_buffer* un_buffer, char* un_string);
void* extraer_info_buffer(t_buffer* un_buffer);
int extraer_int_buffer(t_buffer* un_buffer);
char* extraer_bytes_buffer(t_buffer* un_buffer, uint32_t* tamanio);
uint32_t extraer_uint32_buffer(t_buffer* un_buffer);
char* extraer_string_buffer(t_buffer* un_buffer);

t_paquete* crear_paquete(op_code code_op, t_buffer* un_buffer);
void destruir_paquete(t_paquete* un_paquete);
void* serializar_paquete(t_paquete* un_paquete);
void enviar_paquete(t_paquete* paquete, int conexion);
t_paquete* recibir_paquete(int socket_cliente);


void enviar_handshake_cpu(int conexion, int id_cpu);
void enviar_handshake_io(int conexion, char* nombre_io);
void enviar_handshake_kernel(int conexion, int tamanio); // el tamanio del proceso 


#endif
