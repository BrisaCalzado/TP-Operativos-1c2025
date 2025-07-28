#include <cpu-paginacion.h>

t_tlb tlb; // SI O SI HAY QUE DEJARLA TMB ACA PORQUE SINO NO FUNCIONA

void tlb_init(uint32_t entradas, const char* algoritmo) {
    // Validar algoritmo
    if(strcmp(algoritmo, "FIFO") != 0 && strcmp(algoritmo, "LRU") != 0) {
        log_debug(cpu_log_debug, "Algoritmo de reemplazo no válido: %s", algoritmo);
        exit(EXIT_FAILURE);
    }
    
    tlb.entradas = list_create();
    tlb.cantidad_entradas = entradas;
    tlb.algoritmo_reemplazo = strdup(algoritmo);
    pthread_mutex_init(&tlb.mutex, NULL);
    tlb.contador_tiempo = 0;
    
    log_debug(cpu_log_debug, "TLB inicializada - Entradas: %d, Algoritmo: %s", entradas, algoritmo);
}

uint32_t tlb_obtener_marco(uint32_t pid, uint32_t pagina) {
    pthread_mutex_lock(&tlb.mutex);
    uint32_t marco = -1;
    
    // Buscar entrada que coincida con PID y página
    for(int i = 0; i < list_size(tlb.entradas); i++) {
        t_entrada_tlb* entrada = list_get(tlb.entradas, i);
        
        if(entrada->pid == pid && entrada->pagina == pagina) {
            marco = entrada->marco;
            
            // Actualizar información para LRU
            if(strcmp(tlb.algoritmo_reemplazo, "LRU") == 0) {
                entrada->ultimo_acceso = ++tlb.contador_tiempo;
            }
            
            //LOG OBLIGATORIO
            log_info(cpu_log, "PID: %d - TLB HIT - Pagina: %d", pid, pagina);
            pthread_mutex_unlock(&tlb.mutex);
            return marco;
        }
    }
    
    if(marco == -1) {
        log_info(cpu_log, "PID: %d - TLB MISS - Pagina: %d", pid, pagina);
    }

    pthread_mutex_unlock(&tlb.mutex);
    return marco;
}


void tlb_agregar_entrada(uint32_t pid, uint32_t pagina, uint32_t marco) {
    pthread_mutex_lock(&tlb.mutex);
    
    // 1. Verificar si ya existe la entrada
    bool existe = false;
    for(int i = 0; i < list_size(tlb.entradas); i++) {
        t_entrada_tlb* entrada = list_get(tlb.entradas, i);
        if(entrada->pid == pid && entrada->pagina == pagina) {
            entrada->marco = marco;
            if(strcmp(tlb.algoritmo_reemplazo, "LRU") == 0) {
                entrada->ultimo_acceso = ++tlb.contador_tiempo;
            }
            existe = true;
            break;
        }
    }
    
    if(existe) {
        pthread_mutex_unlock(&tlb.mutex);
        return;
    }
    
    // 2. Si hay espacio, agregar nueva entrada
    if(list_size(tlb.entradas) < tlb.cantidad_entradas) {
        t_entrada_tlb* nueva = malloc(sizeof(t_entrada_tlb));
        nueva->pid = pid;
        nueva->pagina = pagina;
        nueva->marco = marco;
        nueva->tiempo_creacion = ++tlb.contador_tiempo;
        nueva->ultimo_acceso = tlb.contador_tiempo;
        nueva->referencia = true;
        
        list_add(tlb.entradas, nueva);
    } 
    // 3. Si no hay espacio, reemplazar según algoritmo
    else {
        int indice_victima = 0;
        
        if(strcmp(tlb.algoritmo_reemplazo, "FIFO") == 0) {
            // FIFO: la entrada más antigua (menor tiempo_creacion)
            uint64_t menor_tiempo = UINT64_MAX;
            for(int i = 0; i < list_size(tlb.entradas); i++) {
                t_entrada_tlb* entrada = list_get(tlb.entradas, i);
                if(entrada->tiempo_creacion < menor_tiempo) {
                    menor_tiempo = entrada->tiempo_creacion;
                    indice_victima = i;
                }
            }
        } 
        else if(strcmp(tlb.algoritmo_reemplazo, "LRU") == 0) {
            // LRU: la entrada menos recientemente usada (menor ultimo_acceso)
            uint64_t menor_tiempo = UINT64_MAX;
            for(int i = 0; i < list_size(tlb.entradas); i++) {
                t_entrada_tlb* entrada = list_get(tlb.entradas, i);
                if(entrada->ultimo_acceso < menor_tiempo) {
                    menor_tiempo = entrada->ultimo_acceso;
                    indice_victima = i;
                }
            }
        }

        t_entrada_tlb* victima_ptr = list_get(tlb.entradas, indice_victima);
        log_debug(cpu_log_debug, "TLB Victima IDENTIFICADA (Indice %d): P%d Pag.%d, Marco %d (Creacion %lu, Acceso %lu)",
                  indice_victima, victima_ptr->pid, victima_ptr->pagina, victima_ptr->marco,
                  victima_ptr->tiempo_creacion, victima_ptr->ultimo_acceso);

        uint32_t pid_victima_original = victima_ptr->pid;
        uint32_t pagina_victima_original = victima_ptr->pagina;
        
        // Reemplazar la víctima
        t_entrada_tlb* victima = list_get(tlb.entradas, indice_victima);
        victima->pid = pid;
        victima->pagina = pagina;
        victima->marco = marco;
        victima->tiempo_creacion = ++tlb.contador_tiempo;
        victima->ultimo_acceso = tlb.contador_tiempo;
        victima->referencia = true;

         // Log del reemplazo usando los datos originales de la víctima y los nuevos
        log_debug(cpu_log_debug, "TLB Reemplazo - Victima: P%d Pag.%d -> P%d Pag.%d",
                  pid_victima_original, pagina_victima_original, pid, pagina);
        
    }
    
    pthread_mutex_unlock(&tlb.mutex);
}

void tlb_destroy() {
    pthread_mutex_lock(&tlb.mutex);

    list_destroy_and_destroy_elements(tlb.entradas, free);
    free(tlb.algoritmo_reemplazo);

    pthread_mutex_unlock(&tlb.mutex);
    pthread_mutex_destroy(&tlb.mutex);

    log_debug(cpu_log_debug, "TLB destruida correctamente");
}

void tlb_limpiar_por_proceso(uint32_t pid) {
    pthread_mutex_lock(&tlb.mutex);

    for(int i = list_size(tlb.entradas)-1; i >= 0; i--) {
        t_entrada_tlb* entrada = list_get(tlb.entradas, i);
        if(entrada->pid == pid) {
            list_remove_and_destroy_element(tlb.entradas, i, free);
            log_debug(cpu_log_debug, "TLB Limpieza - Eliminada entrada PID: %d, Página: %d", pid, entrada->pagina);
        }
    }

    pthread_mutex_unlock(&tlb.mutex);
}
