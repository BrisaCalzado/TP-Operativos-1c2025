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


void* atender_memoria_cliente(void* fd_ptr);
void enviar_respuesta_simple(int fd, int codigo_op, uint32_t ok);
bool hay_espacio(uint32_t tamanio_proceso);
void cargar_instrucciones(t_proceso_memoria* proceso, const char* path);
t_tabla_pagina* crear_tabla_pagina_nivel(int nivel_actual, int niveles_totales);
t_proceso_memoria* buscar_proceso(uint32_t pid);
t_tabla_pagina* buscar_tabla_raiz(uint32_t pid);

// utils para tablas de páginas
t_entrada_tabla_paginas* buscar_o_crear_entrada_tabla(t_tabla_pagina* tabla_raiz, uint32_t nro_pagina);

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
// Devuelve puntero a la entrada de página del último nivel, o NULL si error
t_entrada_tabla_paginas* buscar_entrada_tabla_paginas_multinivel(t_tabla_pagina* tabla, t_direccion_logica* dir_log);
#endif