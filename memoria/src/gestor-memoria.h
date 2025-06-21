#ifndef MEMORIA_GESTOR_H_
#define MEMORIA_GESTOR_H_
#ifndef GESTOR_MEMORIA_H_
#define GESTOR_MEMORIA_H_

#include <stdlib.h>
#include <stdio.h>

#include <utils/utils.h>
#include <utils/logging.h>
#include <utils/modulo_config.h>
#include <utils/monitores.h>

#include <commons/log.h>
#include <commons/config.h>
#include <config.h>
#include <memoria-estructuras.h>


// Variables globales (SOLO DECLARACIÓN, nunca inicialización aquí)

extern t_log* memoria_log;
extern t_log* memoria_log_debug;
extern t_config* memoria_config;

extern int fd_memoria;
extern int fd_cpu;
extern int fd_kernel;

extern char* PUERTO_ESCUCHA;
extern int TAM_MEMORIA;
extern int TAM_PAGINA;
extern int ENTRADAS_POR_TABLA;
extern int CANTIDAD_NIVELES;
extern int RETARDO_MEMORIA;
extern char* PATH_SWAPFILE;
extern int RETARDO_SWAP;
extern char* LOG_LEVEL;
extern char* DUMP_PATH;
extern char* PATH_INSTRUCCIONES;


// Estructuras globales de memoria
extern t_memoria_system* memoria_global;
extern uint32_t CANTIDAD_FRAMES;
extern bool* bitmap_frames;

extern t_list* lista_global_procesos; // Tu lista de procesos
extern t_log* memoria_log;            // Tu logger
extern int CANTIDAD_NIVELES;          // Niveles de paginación
extern int ENTRADAS_POR_TABLA;        // Entradas por tabla

extern int TAM_PAGINA;
extern bool* bitmap_frames; // array de frames libres/ocupados

#endif // GESTOR_MEMORIA_H_

/* typedef struct {
    int pid;
    char** instrucciones;
    int cantidad_instrucciones;
} t_proceso;

typedef struct {
    int espacio_libre;
    t_proceso* procesos;
    int cantidad_procesos;
} t_memoria;
 */




#endif 