#include <cpu-paginacion.h>

t_cache cache;

// Inicialización y destrucción
void cache_init(uint32_t entradas, const char* algoritmo) {
    if(strcmp(algoritmo, "CLOCK") != 0 && strcmp(algoritmo, "CLOCK-M") != 0) {
        log_debug(cpu_log_debug, "Algoritmo de reemplazo de caché no válido: %s", algoritmo);
        exit(EXIT_FAILURE);
    }

    cache.entradas = list_create();
    cache.cantidad_entradas = entradas;
    cache.algoritmo_reemplazo = strdup(algoritmo);
    pthread_mutex_init(&cache.mutex, NULL);
    cache.puntero_clock = 0;

    log_debug(cpu_log_debug, "Caché de páginas inicializada - Entradas: %d, Algoritmo: %s", entradas, algoritmo);
}

void cache_destroy() {
    pthread_mutex_lock(&cache.mutex);

    for(int i = 0; i < clist_size(cache.entradas); i++) {
        t_entrada_cache* entrada = list_get(cache.entradas, i);
        free(entrada->contenido);
        free(entrada);
    }
    list_destroy(cache.entradas);
    free(cache.algoritmo_reemplazo);

    pthread_mutex_unlock(&cache.mutex);
    pthread_mutex_destroy(&cache.mutex);

    log_debug(cpu_log_debug, "Caché de páginas destruida correctamente");
}

// Operaciones básicas

bool cache_contiene_pagina(uint32_t pid, uint32_t pagina) {
    pthread_mutex_lock(&cache.mutex);
    
    t_entrada_cache* entrada = cache_buscar_entrada(pagina);

    if(entrada != NULL) {
        entrada->referencia = true;
        pthread_mutex_unlock(&cache.mutex);
        // Log obligatotio
        log_info(cpu_log, "PID: %d - Cache Hit - Pagina: %d", pid, pagina);
        return true;
    }
    
    pthread_mutex_unlock(&cache.mutex);
    // Log obligatotio
    log_info(cpu_log, "PID: %d - Cache Miss - Pagina: %d", pid, pagina);
    return false;
}

char* cache_leer_pagina(uint32_t pid, uint32_t pagina, uint32_t marco) {
    pthread_mutex_lock(&cache.mutex);
    
    // Buscar si ya está en caché
    t_entrada_cache* entrada = cache_buscar_entrada(pagina);
    if(entrada != NULL) {
        char* copia = strdup(entrada->contenido);
        entrada->referencia = true;
        pthread_mutex_unlock(&cache.mutex);
        return copia;
    }
    
    // Si no está, traer de memoria
    char* contenido = cache_solicitar_pagina_a_memoria(pid, marco);
    if(contenido == NULL) {
        pthread_mutex_unlock(&cache.mutex);
        return NULL;
    }
    
    // Agregar a caché
    if(list_size(cache.entradas) < cache.cantidad_entradas) {
        cache_agregar_entrada(pid, pagina, contenido, false);
    } else {
        cache_reemplazar_entrada(pid, pagina, contenido, false);
    }
    
    pthread_mutex_unlock(&cache.mutex);
    return contenido;
}


void cache_escribir_pagina(uint32_t pid, uint32_t pagina, uint32_t marco, const char* contenido) {
    pthread_mutex_lock(&cache.mutex);
    
    t_entrada_cache* entrada = cache_buscar_entrada(pagina);
    if(entrada != NULL) {
        free(entrada->contenido);
        entrada->contenido = strdup(contenido);
        entrada->modificada = true;
        entrada->referencia = true;
    } else {
        if(list_size(cache.entradas) < cache.cantidad_entradas) {
            cache_agregar_entrada(pid, pagina, contenido, true);
        } else {
            cache_reemplazar_entrada(pid, pagina, contenido, true);
        }
    }
    
    pthread_mutex_unlock(&cache.mutex);
}

void cache_limpiar_por_proceso(uint32_t pid) {
    pthread_mutex_lock(&cache.mutex);
    
    for(int i = list_size(cache.entradas)-1; i >= 0; i--) {
        t_entrada_cache* entrada = list_get(cache.entradas, i);
        
        if(entrada->pid == pid){
            if(entrada->modificada) {
                cache_escribir_entrada_a_memoria(pid, entrada);
            }
        
            free(entrada->contenido);
            free(entrada);
            list_remove(cache.entradas, i);
        }
        
    }
    
    pthread_mutex_unlock(&cache.mutex);
}

void cache_actualizar_memoria(uint32_t pid) {
    pthread_mutex_lock(&cache.mutex);
    
    for(int i = 0; i < list_size(cache.entradas); i++) {
        t_entrada_cache* entrada = list_get(cache.entradas, i);

        if(entrada->modificada && entrada->pid == pid) {
            cache_escribir_entrada_a_memoria(pid, entrada);
            entrada->modificada = false;
        }
    }
    
    pthread_mutex_unlock(&cache.mutex);
}

//Modularización

t_entrada_cache* cache_buscar_entrada(uint32_t pagina) {
    for(int i = 0; i < list_size(cache.entradas); i++) {
        t_entrada_cache* entrada = list_get(cache.entradas, i);

        if(entrada->pagina == pagina) {
            return entrada;
        }
    }
    return NULL;
}

void cache_agregar_entrada(uint32_t pid, uint32_t pagina, const char* contenido, bool modificada) {
    t_entrada_cache* nueva = malloc(sizeof(t_entrada_cache));
    nueva->pagina = pagina;
    nueva->contenido = strdup(contenido);
    nueva->modificada = modificada;
    nueva->referencia = true;
    
    list_add(cache.entradas, nueva);
    log_debug(cpu_log_debug, "PID: %d - Cache Add - Pagina: %d", pid, pagina);
}

void cache_reemplazar_entrada(uint32_t pid, uint32_t pagina, const char* contenido, bool modificada) {
    int indice_victima;

    //Elegir algoritmo
    if (strcmp(cache.algoritmo_reemplazo, "CLOCK") == 0) {
        indice_victima = cache_encontrar_victima_clock();
    } 
    if(strcmp(cache.algoritmo_reemplazo, "CLOCK-M") == 0) {
        indice_victima = cache_encontrar_victima_clock_m();
    }

    if(indice_victima == -1) return;
    
    t_entrada_cache* victima = list_get(cache.entradas, indice_victima);
    
    if(victima->modificada) {
        cache_escribir_entrada_a_memoria(victima->pid, victima);
    }
    
    free(victima->contenido);
    free(victima);
    
    t_entrada_cache* nueva = malloc(sizeof(t_entrada_cache));
    nueva->pagina = pagina;
    nueva->contenido = strdup(contenido);
    nueva->modificada = modificada;
    nueva->referencia = true;
    
    list_replace(cache.entradas, indice_victima, nueva);
    log_debug(cpu_log_debug, "PID: %d - Cache Replace - Pagina: %d (Reemplazada)", pid, pagina);
    
    //avanzar ptro para la proxima búsqueda
    cache.puntero_clock = (cache.puntero_clock + 1) % cache.cantidad_entradas;
}


int cache_encontrar_victima_clock_m() {
    int entradas = cache.cantidad_entradas;

    // Vuelta 1: Buscar 00
    for (int i = 0; i < entradas; i++) {
        t_entrada_cache* entrada = list_get(cache.entradas, cache.puntero_clock);
        if (!entrada->referencia && !entrada->modificada) {
            return cache.puntero_clock;
        }
        cache.puntero_clock = (cache.puntero_clock + 1) % entradas;
    }

    // Vuelta 2: Buscar 01, limpiar si referencia == 1 (pero no evaluar si es víctima)
    for (int i = 0; i < entradas; i++) {
        t_entrada_cache* entrada = list_get(cache.entradas, cache.puntero_clock);

        if (!entrada->referencia && entrada->modificada) {
            return cache.puntero_clock;
        }

        if (entrada->referencia) {
            entrada->referencia = false; //solo limpio, no evalúo nada
        }

        cache.puntero_clock = (cache.puntero_clock + 1) % entradas;
    }

    // Vuelta 3: Buscar 00 nuevamente
    for (int i = 0; i < entradas; i++) {
        t_entrada_cache* entrada = list_get(cache.entradas, cache.puntero_clock);
        if (!entrada->referencia && !entrada->modificada) {
            return cache.puntero_clock;
        }
        cache.puntero_clock = (cache.puntero_clock + 1) % entradas;
    }

    // Vuelta 4: Buscar 01 nuevamente (ya con referencias limpias)
    for (int i = 0; i < entradas; i++) {
        t_entrada_cache* entrada = list_get(cache.entradas, cache.puntero_clock);
        if (!entrada->referencia && entrada->modificada) {
            return cache.puntero_clock;
        }
        cache.puntero_clock = (cache.puntero_clock + 1) % entradas;
    }

    return -1; // No se encontró víctima
}

int cache_encontrar_victima_clock() {
    int entradas = cache.cantidad_entradas;

    for (int i = 0; i < entradas * 2; i++) {
        t_entrada_cache* entrada = list_get(cache.entradas, cache.puntero_clock);

        if (!entrada->referencia) {
            return cache.puntero_clock;
        }

        entrada->referencia = false;
        cache.puntero_clock = (cache.puntero_clock + 1) % entradas;
    }

    return -1;
}

void cache_escribir_entrada_a_memoria(uint32_t pid, t_entrada_cache* entrada) {
    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pid);
    cargar_uint32_buffer(buffer, entrada->pagina * config_paginacion.tam_pagina);
    cargar_string_buffer(buffer, entrada->contenido);
    
    t_paquete* paquete = crear_paquete(OPCODE_ACTUALIZAR_PAGINA, buffer);
    enviar_paquete(paquete, fd_memoria);
    destruir_paquete(paquete);

    entrada->modificada = false;
    
    // Log obligatotio
    log_info(cpu_log, "PID: %d - Memory Update - Página: %d", pid, entrada->pagina);
}

char* cache_solicitar_pagina_a_memoria(uint32_t pid, uint32_t marco) {
    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pid);
    cargar_uint32_buffer(buffer, marco * config_paginacion.tam_pagina);
    cargar_uint32_buffer(buffer, config_paginacion.tam_pagina);
    
    t_paquete* paquete = crear_paquete(OPCODE_LEER_PAGINA, buffer);
    enviar_paquete(paquete, fd_memoria);
    destruir_paquete(paquete);
    
    t_paquete* respuesta = recibir_paquete(fd_memoria);
    if(respuesta == NULL || respuesta->codigo_operacion != OPCODE_VALOR_PAGINA) {
        if(respuesta) destruir_paquete(respuesta);
        return NULL;
    }
    
    char* contenido = extraer_string_buffer(respuesta->buffer);
    destruir_paquete(respuesta);
    return contenido;
}

