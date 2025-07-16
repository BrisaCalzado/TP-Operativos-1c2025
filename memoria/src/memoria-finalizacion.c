#include <memoria-finalizacion.h>
#include "memoria-admin.h"


void log_metricas_proceso(uint32_t pid) { //obligatorio
    t_proceso_memoria* proceso = buscar_proceso(pid);
    if (!proceso) return;
    log_info(memoria_log, "Destrucción de Proceso: ## PID: %u - Proceso Destruido - Métricas - Acc.T.Pag: %d; Inst.Sol.: %d; SWAP: %d; Mem.Prin.: %d; Lec.Mem.: %d; Esc.Mem.: %d", 
        proceso->pid,
        proceso->accesos_tabla_paginas,
        proceso->instrucciones_solicitadas,
        proceso->bajadas_swap,
        proceso->subidas_mem_prin,
        proceso->lecturas_mem,
        proceso->escrituras_mem);
    
}

bool finalizar_proceso_en_memoria(uint32_t pid) {
    int index = -1;
    for (int i = 0; i < list_size(memoria_global->procesos); i++) {
        t_proceso_memoria* proceso = list_get(memoria_global->procesos, i);
        if (proceso && proceso->pid == pid) {
            index = i;
            break;
        }
    }
    if (index == -1) {
        log_error(memoria_log_debug, "No se encontró el proceso PID %d para finalizar", pid);
        return false; // No encontrado
        } 

    t_proceso_memoria* proceso = list_remove(memoria_global->procesos, index);

    if (!proceso) {
        log_error(memoria_log_debug, "Error interno: proceso NULL tras remover de lista");
        return false;
    }

    if (proceso != NULL) {
        // 1. Liberar todos los frames en RAM y slots de swap usados por el proceso
        int* indices = calloc(CANTIDAD_NIVELES, sizeof(int));
        log_debug(memoria_log_debug, "Libera frames y swap PID %d", pid);
        recorrer_tabla_paginas_rec(proceso->tabla_raiz, 0, indices, liberar_frames_y_swap_callback, NULL);
        
        free(indices);

        // 2. Eliminar tablas de páginas multinivel
        liberar_tabla_pagina_nivel(proceso->tabla_raiz, 0, CANTIDAD_NIVELES);

        // 3. Liberar instrucciones asociadas
        if (proceso->instrucciones != NULL) {
            for (int i = 0; i < proceso->cantidad_instrucciones; i++) {
                free(proceso->instrucciones[i]);
            }
            free(proceso->instrucciones);
        }

        // 4. Loguear métricas finales antes de liberar la estructura
        log_metricas_proceso(proceso->pid);

        // 5. Liberar la estructura del proceso
        free(proceso);

        return true;
    }
    return false;
}

void liberar_frames_y_swap_callback(t_entrada_tabla_paginas* entrada, int nivel, int* indices, void* ctx) {
    if (entrada->presente && entrada->frame != -1) {
        if (entrada->frame >= 0 && entrada->frame < memoria_global->frames_totales) {
            memoria_global->frames[entrada->frame].ocupado = false;
            memoria_global->frames[entrada->frame].pid = 0;
            memoria_global->frames[entrada->frame].pagina = 0;
            entrada->presente = false;
            entrada->frame = -1;
        } else {
            log_error(memoria_log, "Frame fuera de rango al liberar: %d", entrada->frame);
        }
    }

    if (entrada->swap_offset != -1) {
        bitmap_swap_slots[entrada->swap_offset] = false;
        entrada->swap_offset = -1;
    }
}