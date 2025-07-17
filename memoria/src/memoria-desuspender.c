#include "memoria-admin.h"
#include "memoria-estructuras.h"
#include <stdbool.h>
#include <stdint.h>
#include <commons/collections/list.h>
#include <stdlib.h>
#include <string.h>

void obtener_indices_niveles(uint32_t pagina, int* indices, int niveles, int entradas_por_tabla) {
    for(int i = niveles - 1; i >= 0; i--) {
        indices[i] = pagina % entradas_por_tabla;
        pagina /= entradas_por_tabla;
    }
}

t_entrada_tabla_paginas* buscar_entrada_tabla_pagina(t_tabla_pagina* raiz, uint32_t pagina, int niveles, int entradas_por_tabla) {
    int indices[niveles];
    obtener_indices_niveles(pagina, indices, niveles, entradas_por_tabla);

    t_tabla_pagina* tabla = raiz;
    for (int nivel = 0; nivel < niveles - 1; nivel++) {
        tabla = tabla->entradas[indices[nivel]].subtabla;
    }
    return &tabla->entradas[indices[niveles - 1]];
}

t_proceso_memoria* buscar_proceso_suspendido(uint32_t pid) {
    for (int i = 0; i < list_size(memoria_global->procesos); ++i) {
        t_proceso_memoria* proc = list_get(memoria_global->procesos, i);
        if (proc->pid == pid && proc->en_swap)
            return proc;
    }
    return NULL;
}

bool cargar_proceso_de_swap(t_proceso_memoria* proceso) {
    uint32_t paginas_necesarias = (proceso->tamanio + TAM_PAGINA - 1) / TAM_PAGINA;

    // Verificar espacio
    uint32_t frames_libres = 0;
    for (int i = 0; i < memoria_global->frames_totales; i++)
        if (!memoria_global->frames[i].ocupado) frames_libres++;
    if (frames_libres < paginas_necesarias)
        return false;

    FILE* archivo_swap = fopen(PATH_SWAPFILE, "rb+");
    if (!archivo_swap) return false;

    for (uint32_t pagina = 0; pagina < paginas_necesarias; pagina++) {
        // Buscar un frame libre
        int frame = -1;
        for (int f = 0; f < memoria_global->frames_totales; f++) {
            if (!memoria_global->frames[f].ocupado) {
                frame = f;
                // Marcar el frame como ocupado y registrar el dueño y página
                memoria_global->frames[f].ocupado = true;
                memoria_global->frames[f].pid = proceso->pid;
                memoria_global->frames[f].pagina = pagina;
                break;
            }
        }
        if (frame == -1) {
            fclose(archivo_swap);
            return false;
        }

        // Buscar la entrada de tabla de páginas multinivel
        t_entrada_tabla_paginas* entrada = buscar_entrada_tabla_pagina(
            proceso->tabla_raiz, pagina, CANTIDAD_NIVELES, ENTRADAS_POR_TABLA);

        if (!entrada || entrada->swap_offset == -1) {
            fclose(archivo_swap);
            return false;
        }

        // Leer desde swap al marco de memoria principal
        fseek(archivo_swap, entrada->swap_offset, SEEK_SET);
        fread(memoria_global->espacio_usuario + frame * TAM_PAGINA, 1, TAM_PAGINA, archivo_swap);

        // Actualizar la entrada
        entrada->presente = true;
        entrada->frame = frame;
        entrada->swap_offset = -1;
        entrada->modificada = false;
    }
    fclose(archivo_swap);
    proceso->en_swap = false;
    proceso->subidas_mem_prin++;
    return true;
}

void mover_a_memoria_principal(t_proceso_memoria* proceso) {
    proceso->en_swap = false;
    // Si usas alguna lista especial, actualízala aquí
}

bool desuspender_proceso(uint32_t pid) {
    t_proceso_memoria* proceso = buscar_proceso_suspendido(pid);
    if (!proceso) return false;
    if (!cargar_proceso_de_swap(proceso)) return false;
    mover_a_memoria_principal(proceso);
    return true;
}

/*bool cargar_proceso_de_swap(t_proceso_memoria* proceso) {
    uint32_t paginas_necesarias = (proceso->tamanio + TAM_PAGINA - 1) / TAM_PAGINA;

    // Verificar espacio
    uint32_t frames_libres = 0;
    for (int i = 0; i < CANTIDAD_FRAMES; i++)
        if (!bitmap_frames[i]) frames_libres++;
    if (frames_libres < paginas_necesarias)
        return false;

    FILE* archivo_swap = fopen(PATH_SWAPFILE, "rb+");
    if (!archivo_swap) return false;

    for (uint32_t pagina = 0; pagina < paginas_necesarias; pagina++) {
        // Buscar un frame libre
        int frame = -1;
        for (int f = 0; f < CANTIDAD_FRAMES; f++) {
            if (!bitmap_frames[f]) {
                frame = f;
                bitmap_frames[f] = true;
                break;
            }
        }
        if (frame == -1) {
            fclose(archivo_swap);
            return false;
        }

        // Buscar la entrada de tabla de páginas multinivel
        t_entrada_tabla_paginas* entrada = buscar_entrada_tabla_pagina(proceso->tabla_raiz, pagina, CANTIDAD_NIVELES, ENTRADAS_POR_TABLA);
        if (!entrada || entrada->swap_offset == -1) {
            // Página inconsistente
            fclose(archivo_swap);
            return false;
        }

        // Leer desde swap al marco de memoria principal
        fseek(archivo_swap, entrada->swap_offset, SEEK_SET);
        fread(memoria_global->espacio_usuario + frame * TAM_PAGINA, 1, TAM_PAGINA, archivo_swap);

        // Actualizar la entrada
        entrada->presente = true;
        entrada->frame = frame;
        entrada->swap_offset = -1;
        entrada->modificada = false;
    }
    fclose(archivo_swap);

    proceso->en_swap = false;
    proceso->subidas_mem_prin++;
    return true;
}*/
