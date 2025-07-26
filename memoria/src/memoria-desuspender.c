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

/*bool cargar_proceso_de_swap(t_proceso_memoria* proceso) {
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
        fseek(archivo_swap, entrada->swap_offset * TAM_PAGINA, SEEK_SET);
        fread(memoria_global->espacio_usuario + frame * TAM_PAGINA, 1, TAM_PAGINA, archivo_swap);

        // Actualizar la entrada
        entrada->presente = true;
        entrada->frame = frame;
        entrada->swap_offset = -1;
        entrada->modificada = false;

        proceso->subidas_mem_prin++;
    }
    fclose(archivo_swap);
    proceso->en_swap = false;
    return true;
}*/

bool cargar_proceso_de_swap(t_proceso_memoria* proceso) {
    uint32_t paginas_necesarias = (proceso->tamanio + TAM_PAGINA - 1) / TAM_PAGINA;

    // Verificar espacio con mutex protegido
    pthread_mutex_lock(&memoria_global->mutex);
    uint32_t frames_libres = 0;
    for (int i = 0; i < memoria_global->frames_totales; i++)
        if (!memoria_global->frames[i].ocupado) frames_libres++;
    
    if (frames_libres < paginas_necesarias) {
        pthread_mutex_unlock(&memoria_global->mutex);
        log_warning(memoria_log, "No hay suficientes frames libres (%d) para proceso %u (necesita %d)", 
                   frames_libres, proceso->pid, paginas_necesarias);
        return false;
    }

    FILE* archivo_swap = fopen(PATH_SWAPFILE, "rb+");
    if (!archivo_swap) {
        pthread_mutex_unlock(&memoria_global->mutex);
        log_error(memoria_log, "No se pudo abrir archivo swap para proceso %u", proceso->pid);
        return false;
    }

    bool exito = true;
    for (uint32_t pagina = 0; pagina < paginas_necesarias; pagina++) {
        // Buscar un frame libre
        int frame = -1;
        for (int f = 0; f < memoria_global->frames_totales; f++) {
            if (!memoria_global->frames[f].ocupado) {
                frame = f;
                memoria_global->frames[f].ocupado = true;
                memoria_global->frames[f].pid = proceso->pid;
                memoria_global->frames[f].pagina = pagina;
                break;
            }
        }
        
        if (frame == -1) {
            log_error(memoria_log, "Error inesperado: no se encontró frame para página %u de proceso %u", 
                     pagina, proceso->pid);
            exito = false;
            break;
        }

        // Buscar entrada en tabla de páginas
        t_entrada_tabla_paginas* entrada = buscar_entrada_tabla_pagina(
            proceso->tabla_raiz, pagina, CANTIDAD_NIVELES, ENTRADAS_POR_TABLA);

        if (!entrada || entrada->swap_offset == -1) {
            log_error(memoria_log, "Entrada inválida o página %u no en swap para proceso %u", 
                     pagina, proceso->pid);
            memoria_global->frames[frame].ocupado = false; // Liberar el frame reservado
            exito = false;
            break;
        }

        // Leer desde swap (con mutex protegido)
        pthread_mutex_lock(&mutex_swapfile);
        fseek(archivo_swap, entrada->swap_offset * TAM_PAGINA, SEEK_SET);
        size_t leidos = fread(memoria_global->espacio_usuario + frame * TAM_PAGINA, 
                             1, TAM_PAGINA, archivo_swap);
        pthread_mutex_unlock(&mutex_swapfile);

        if (leidos != TAM_PAGINA) {
            log_error(memoria_log, "Error leyendo página %u desde swap para proceso %u", 
                     pagina, proceso->pid);
            memoria_global->frames[frame].ocupado = false;
            exito = false;
            break;
        }

        // Actualizar entrada (ya protegido por mutex_procesos)
        entrada->presente = true;
        entrada->frame = frame;
        entrada->modificada = false;
        
        // Liberar slot de swap en el bitmap
        pthread_mutex_lock(&mutex_bitmap_swap);
        bitmap_swap_slots[entrada->swap_offset] = false;
        entrada->swap_offset_anterior = entrada->swap_offset;
        entrada->swap_offset = -1;
        pthread_mutex_unlock(&mutex_bitmap_swap);

        proceso->subidas_mem_prin++;
        aplicar_retardo_swap();
    }

    fclose(archivo_swap);
    pthread_mutex_unlock(&memoria_global->mutex);
    
    if (exito) {
        proceso->en_swap = false;
        log_info(memoria_log, "Proceso %u cargado desde swap exitosamente (%d páginas)", 
                proceso->pid, paginas_necesarias);
    } else {
        // Limpiar frames asignados parcialmente
        for (int f = 0; f < memoria_global->frames_totales; f++) {
            if (memoria_global->frames[f].pid == proceso->pid) {
                memoria_global->frames[f].ocupado = false;
                memoria_global->frames[f].pid = 0;
                memoria_global->frames[f].pagina = 0;
            }
        }
    }

    return exito;
}

/*void mover_a_memoria_principal(t_proceso_memoria* proceso) {
    proceso->en_swap = false;
}*/

void mover_a_memoria_principal(t_proceso_memoria* proceso) {

    proceso->en_swap = false;
    
    log_debug(memoria_log_debug, "Proceso %u movido a memoria principal", proceso->pid);
}

/*bool desuspender_proceso(uint32_t pid) {
    t_proceso_memoria* proceso = buscar_proceso_suspendido(pid);
    if (!proceso) return false;
    if (!cargar_proceso_de_swap(proceso)) return false;
    mover_a_memoria_principal(proceso);
    return true;
}*/

/*bool desuspender_proceso(uint32_t pid) {
    t_proceso_memoria* proceso = buscar_proceso_suspendido(pid);
    if (!proceso) {
        return false;
    }
    if (!cargar_proceso_de_swap(proceso)) {
        return false;
    }
    mover_a_memoria_principal(proceso);

    size_t bytes_a_limpiar = proceso->tamanio;
    void* buffer_ceros = calloc(1, bytes_a_limpiar);

    if (buffer_ceros == NULL) {
        fprintf(stderr, "Advertencia: No se pudo asignar memoria para limpiar el slot %d de SWAP. Continuará sin limpiar.\n", proceso->swap_slot);
    } else {
        if (!escribir_pagina_swap(proceso->swap_slot, buffer_ceros, bytes_a_limpiar)) {
            fprintf(stderr, "Advertencia: Falló la escritura de ceros en el slot %d de SWAP. El contenido anterior puede persistir.\n", proceso->swap_slot);
        }
        free(buffer_ceros);
    }
    
    liberar_slot_swap(proceso->swap_slot);

    proceso->en_swap = false;
    
    proceso->swap_slot = -1;

    return true;
}*/

bool desuspender_proceso(uint32_t pid) {
    t_proceso_memoria* proceso = buscar_proceso_suspendido(pid);
    if (!proceso) {
        log_error(memoria_log, "No se pudo encontrar proceso suspendido PID %u", pid);
        return false;
    }

    pthread_mutex_lock(&memoria_global->mutex_procesos);

    // 1. Cargar todas las páginas del proceso desde swap
    if (!cargar_proceso_de_swap(proceso)) {
        log_error(memoria_log, "Error al cargar proceso %u desde swap", pid);
        pthread_mutex_unlock(&memoria_global->mutex_procesos);
        return false;
    }

    // 2. Mover a memoria principal (actualiza estado)
    mover_a_memoria_principal(proceso);

    // 3. Limpieza selectiva de las páginas del proceso en swap
    limpiar_swapfile_selectivo(proceso);

    pthread_mutex_unlock(&memoria_global->mutex_procesos);

    log_info(memoria_log, "Proceso %u desuspendido exitosamente (swap limpiado)", pid);
    return true;
}

