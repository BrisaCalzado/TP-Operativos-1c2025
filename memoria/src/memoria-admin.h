#ifndef MEMORIA_ADMIN_H_
#define MEMORIA_ADMIN_H_

#include "gestor-memoria.h"
#include "memoria-kernel.h"
#include "memoria-cpu.h"
#include "memoria-swap.h"
#include "memoria-estructuras.h"
#include <commons/collections/list.h>
#include <commons/log.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <pthread.h>


t_memoria_system* inicializar_memoria_system(t_config_memoria* config);
void* atender_memoria_cliente(void* fd_ptr);
void enviar_respuesta_simple(int fd, int codigo_op, uint32_t ok);
bool hay_espacio(uint32_t tamanio_proceso);
void cargar_instrucciones(t_proceso_memoria* proceso, const char* path);
t_tabla_pagina* crear_tabla_pagina_nivel(int nivel_actual, int niveles_totales);
t_proceso_memoria* buscar_proceso(uint32_t pid);
int get_swap_slot_libre(void);
bool escribir_pagina_swap(int swap_offset, void* page_data, size_t tamanio_pagina);
void leer_memoria(uint32_t pid, uint32_t direccion_fisica, size_t tamanio, void* destino);
bool escribir_memoria(uint32_t pid, uint32_t direccion_fisica, void* datos, size_t tamanio);
bool generar_memory_dump(uint32_t pid);
// Utilidades para recorrer tablas de páginas
void recorrer_tabla_paginas_rec(
    t_tabla_pagina* tabla,
    int nivel_actual,
    int* indices,
    void (*accion)(t_entrada_tabla_paginas*, int, int*, void*),
    void* context
);

void recorrer_todas_las_paginas(
    t_tabla_pagina* tabla_raiz,
    void (*accion)(t_entrada_tabla_paginas*, int, int*, void*),
    void* context
);

#endif // MEMORIA_ADMIN_H_


//t_memoria* crear_memoria();
//void cargar_instrucciones(t_memoria* memoria, int pid, const char* filename);
//char** obtener_instrucciones(t_memoria* memoria, int pid, int* cantidad);
//int obtener_espacio_libre(t_memoria* memoria);
