#include "memoria.h"
#include "memoria-estructuras.h"
#include "memoria-admin.h"
#include <stdint.h>
#include <stdlib.h>

extern int TAM_PAGINA;
extern bool* bitmap_frames; // array de frames libres/ocupados


// Callback para suspender una página si está presente
void suspender_pagina_si_presente(t_entrada_tabla_paginas* entrada, int nivel, int* indices, void* context) {
    t_suspend_context* ctx = (t_suspend_context*)context;
    t_proceso_memoria* proceso = ctx->proceso;
    bool* error = ctx->error;

    if (entrada->presente) {
        int frame = entrada->frame;
        void* origen = memoria_global->espacio_usuario + frame * TAM_PAGINA;

        // Obtener o asignar offset de swap
        int swap_offset = (entrada->swap_offset == -1) ? get_swap_slot_libre(proceso) : entrada->swap_offset;
        if (swap_offset == -1) {
            log_error(memoria_log, "No hay espacio en SWAP para suspender la página del proceso %d (frame %d)", proceso->pid, frame);
            *error = true;
            return;
        }

        escribir_pagina_swap(swap_offset, origen, TAM_PAGINA);
        entrada->swap_offset = swap_offset;
        entrada->presente = false;
        entrada->frame = -1;
        bitmap_frames[frame] = false;

        proceso->bajadas_swap++;
        log_info(memoria_log, "Página suspendida de PID %d (frame %d -> swap offset %d)", proceso->pid, frame, swap_offset);
    }
}

// Funciones para recorrer la tabla de páginas (multinivel)
void recorrer_tabla_paginas_rec(t_tabla_pagina* tabla, int nivel_actual, int* indices, void (*accion)(t_entrada_tabla_paginas*, int, int*, void*), void* context) {
    extern int ENTRADAS_POR_TABLA;
    extern int CANTIDAD_NIVELES;
    for (int i = 0; i < ENTRADAS_POR_TABLA; i++) {
        indices[nivel_actual] = i;
        t_entrada_tabla_paginas* entrada = &tabla->entradas[i];
        if (nivel_actual < CANTIDAD_NIVELES - 1) {
            if (entrada->subtabla)
                recorrer_tabla_paginas_rec(entrada->subtabla, nivel_actual + 1, indices, accion, context);
        } else {
            accion(entrada, nivel_actual, indices, context);
        }
    }
}

void recorrer_todas_las_paginas(t_tabla_pagina* tabla_raiz, void (*accion)(t_entrada_tabla_paginas*, int, int*, void*), void* context) {
    extern int CANTIDAD_NIVELES;
    int indices[CANTIDAD_NIVELES];
    for(int i = 0; i < CANTIDAD_NIVELES; i++) indices[i] = 0;
    recorrer_tabla_paginas_rec(tabla_raiz, 0, indices, accion, context);
}

// Función principal de suspensión
bool suspender_proceso(uint32_t pid) {
    t_proceso_memoria* proceso = buscar_proceso(pid);
    if (!proceso) {
        log_error(memoria_log, "No se encontró el proceso con PID %d", pid);
        return false;
    }

    bool error = false;
    t_suspend_context context = { proceso, &error };

    recorrer_todas_las_paginas(proceso->tabla_raiz, suspender_pagina_si_presente, &context);

    if (error) {
        log_error(memoria_log, "Fallo la suspensión del proceso %d: no se pudo bajar alguna página a SWAP.", pid);
        return false;
    }

    proceso->en_swap = true;
    log_info(memoria_log, "Proceso %d suspendido y bajado a swap", pid);
    return true;
}