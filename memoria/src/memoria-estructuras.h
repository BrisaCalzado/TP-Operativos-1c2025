//////////////////////////////////PAGINAS
#ifndef MEMORIA_ESTRUCTURAS_H
#define MEMORIA_ESTRUCTURAS_H

#include <commons/collections/list.h>
#include <pthread.h>
#include <stdint.h>
// Estructura para tablas de páginas multinivel
typedef struct t_tabla_pagina t_tabla_pagina; // Forward declaration (Anunciar al compilador que existe un struct con un nombre específico, pero sin dar su definición completa en ese momento. 
//esto lo hago pq se referencian mutuamente

typedef struct {
int fd;                 // file descriptor de swapfile.bin
char* path;             // ruta al archivo de swap
size_t tamanio;         // tamaño total en bytes
int paginas_totales;    // cantidad de páginas que puede alojar
bool* bitmap;           // array: true=ocupado, false=libre; índice = slot de página
pthread_mutex_t mutex;  // para concurrencia
} t_swap_manager;

typedef struct {
    bool ocupado;      // true=ocupado, false=libre
    uint32_t pid;      // PID del proceso dueño, si ocupado
    uint32_t pagina;   // Número de página (dentro del proceso)
} t_frame;

typedef struct {
    int frame;                  // -1 si no tiene marco asignado (último nivel)
    bool presente;              // si está en memoria
    bool modificada;            // dirty bit
    int swap_offset;           // offset en SWAP, -1 si no fue bajada
    t_tabla_pagina* subtabla;   // NULL si es último nivel
} t_entrada_tabla_paginas;


typedef struct t_tabla_pagina{
    t_entrada_tabla_paginas* entradas;
} t_tabla_pagina;

// Dirección lógica descompuesta
typedef struct {
    uint32_t* entradas; // Array con los índices por nivel (se genera al traducir)
    uint32_t offset;    // Offset dentro de la página
} t_direccion_logica;


/// 
typedef struct {
    uint32_t pid;
    uint32_t tamanio; // en bytes
    char** instrucciones; // pseudocod
    int cantidad_instrucciones;
    t_tabla_pagina* tabla_raiz;

    // Para SWAP
    int swap_slot;
    bool en_swap;
    // Métricas
    int accesos_tabla_paginas;
    int instrucciones_solicitadas;
    int bajadas_swap;
    int subidas_mem_prin;
    int lecturas_mem;
    int escrituras_mem;

} t_proceso_memoria;

typedef struct {
    void* espacio_usuario; // Espacio contiguo de memoria
    t_frame* frames;
    int frames_totales; // Marcos totales
    
    t_list* procesos; // Procesos activos
    
    pthread_mutex_t mutex; // Para concurrencia
    pthread_mutex_t mutex_procesos;
} t_memoria_system;

// Estructura de contexto auxiliar para callbacks de suspensión
typedef struct {
    t_proceso_memoria* proceso;
    bool* error;
} t_suspend_context;

//copy de struct de diego
/* typedef struct {
    int ocupado;      // 0 = libre, 1 = ocupado
    int pid;          // PID del proceso
    int pagina;       // Número de página asignada
} t_frame; */

/*typedef struct {
    int cantidad_frames;
    t_frame* frames;
    t_config_memoria* config;
} t_memoria_principal;

 memprincipal + system 
typedef struct {
    t_memoria_principal* memoria_principal;
    t_list* procesos; // Lista de t_proceso_memoria*
    pthread_mutex_t mutex;
} t_memoria_system;
 */
#endif