#include "memoria.h"
#include "memoria-estructuras.h"
#include "memoria-admin.h"
#include <stdint.h>
#include <stdlib.h>

// Callback para suspender una página si está presente
void suspender_pagina_si_presente(t_entrada_tabla_paginas* entrada, int nivel, int* indices, void* context) {
    t_suspend_context* ctx = (t_suspend_context*)context;
    t_proceso_memoria* proceso = ctx->proceso;
    bool* error = ctx->error;

    if (entrada->presente) {
        int frame = entrada->frame;
        // CHEQUEO DEFENSIVO
        if (frame < 0 || frame >= memoria_global->frames_totales) {
            log_error(memoria_log, "Frame inválido: %d (PID %d)", frame, proceso->pid);
            *error = true;
            return;
        }
        void* origen = memoria_global->espacio_usuario + frame * TAM_PAGINA;

        // Obtener o asignar offset de swap
        int swap_offset = (entrada->swap_offset == -1) ? get_swap_slot_libre() : entrada->swap_offset;
        if (swap_offset == -1) {
            log_error(memoria_log_debug, "No hay espacio en SWAP para suspender la página del proceso %d (frame %d)", proceso->pid, frame);
            *error = true;
            return;
        }

        if(escribir_pagina_swap(swap_offset, origen, TAM_PAGINA)){
            // MARCAR EL SLOT DE SWAP COMO OCUPADO
            bitmap_swap_slots[swap_offset] = true;
            entrada->swap_offset = swap_offset;
            entrada->presente = false;
            entrada->frame = -1;

            // ACTUALIZAR FRAME (NUEVA ESTRUCTURA)
            memoria_global->frames[frame].ocupado = false;
            memoria_global->frames[frame].pid = 0;
            memoria_global->frames[frame].pagina = 0;

            proceso->bajadas_swap++;
            log_debug(memoria_log_debug, "Página suspendida de PID %d (frame %d -> swap offset %d)", proceso->pid, frame, swap_offset);
        }
    }
}



// Función principal de suspensión
bool suspender_proceso(uint32_t pid) {
    pthread_mutex_lock(&memoria_global->mutex_procesos);
    t_proceso_memoria* proceso = buscar_proceso(pid);
    if (!proceso) {
        log_error(memoria_log_debug, "No se encontró el proceso con PID %d", pid);
        return false;
    }

    bool error = false;
    t_suspend_context context = { proceso, &error };
    
    recorrer_todas_las_paginas(proceso->tabla_raiz, suspender_pagina_si_presente, &context);

    if (error) {
        pthread_mutex_unlock(&memoria_global->mutex_procesos);
        log_debug(memoria_log_debug, "Fallo la suspensión del proceso %d: no se pudo bajar alguna página a SWAP.", pid);
        return false;
    }
    
    proceso->en_swap = true;

    if (proceso->cantidad_paginas > 0)
    proceso->bajadas_swap++;

    aplicar_retardo_swap();
    
    pthread_mutex_unlock(&memoria_global->mutex_procesos);
    
    log_debug(memoria_log_debug, "Proceso %d suspendido y bajado a swap", pid);
    return true;
}