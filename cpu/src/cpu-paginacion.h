#ifndef CPU_PAGINACION_H_
#define CPU_PAGINACION_H_

#include <gestor-cpu.h>

//MMU

typedef struct {
    uint32_t tam_pagina;
    uint32_t niveles;
    uint32_t entradas_por_tabla;
    bool cache_habilitada;
    bool tlb_habilitada;
} t_config_paginacion;

extern t_config_paginacion config_paginacion;

void obtener_config_paginacion_memoria();
uint32_t traducir_direccion(uint32_t dir_logica, uint32_t pid);

//TLB

typedef struct {
    uint32_t pid;      // ID del proceso dueño de la entrada
    uint32_t pagina;   // Número de página lógica
    uint32_t marco;    // Número de marco físico
    // Campos para algoritmos de reemplazo:
    uint64_t tiempo_creacion; //solo para FIFO
    uint64_t ultimo_acceso; // sola para LRU 
    bool referencia;    // Para algoritmos CLOCK (aunque no se piden en TLB)
} t_entrada_tlb;

typedef struct {
    t_list* entradas;       // Lista de entradas TLB
    uint32_t cantidad_entradas;     // Máximo de entradas (de config)
    char* algoritmo_reemplazo;          // "FIFO" o "LRU" (de config)
    pthread_mutex_t mutex;
    uint64_t contador_tiempo;           
} t_tlb;

extern t_tlb tlb;  // Variable global

void tlb_init(uint32_t entradas, const char* algoritmo);
uint32_t tlb_obtener_marco(uint32_t pid, uint32_t pagina);
void tlb_agregar_entrada(uint32_t pid, uint32_t pagina, uint32_t marco);
void tlb_destroy();
void tlb_limpiar_por_proceso(uint32_t pid);


//CACHE

typedef struct {
    uint32_t pid; 
    uint32_t pagina;
    char* contenido;
    bool modificada;
    bool referencia; 
    uint32_t dir_logica;
} t_entrada_cache;

typedef struct {
    t_list* entradas;
    uint32_t cantidad_entradas;
    char* algoritmo_reemplazo;
    pthread_mutex_t mutex;
    uint32_t puntero_clock; //referencia a cada entrada de la lista
} t_cache;

extern t_cache cache;

// Inicialización y destrucción
void cache_init(uint32_t entradas, const char* algoritmo);
void cache_destroy();

// Algoritmos
int cache_encontrar_victima_clock_m();
int cache_encontrar_victima_clock();

// Operacione básicas
char *cache_leer_entrada(uint32_t pid, uint32_t pagina, uint32_t tamanio);
void cache_almacenar_pagina(uint32_t pid, uint32_t pagina, uint32_t dir_fisica, uint32_t dir_logica);
void cache_agregar_entrada(uint32_t pid, uint32_t pagina, uint32_t dir_fisica, uint32_t dir_logica);
void cache_reemplazar_entrada(uint32_t pid, uint32_t pagina, uint32_t dir_fisica, uint32_t dir_logica);


// Modularización
t_entrada_cache *cache_buscar_entrada(uint32_t pid, uint32_t pagina);
void cache_limpiar_por_proceso(uint32_t pid);

// Con Memoria
char* cache_solicitar_pagina_a_memoria(uint32_t pid, uint32_t dir_fisica, uint32_t dir_logica);
void cache_actualizar_memoria(uint32_t pid);
void cache_escribir_entrada_a_memoria(uint32_t pid, t_entrada_cache* entrada);


#endif