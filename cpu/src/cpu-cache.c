#include <cpu-paginacion.h>

t_cache cache;

// Inicialización y destrucción
void cache_init(uint32_t entradas, const char *algoritmo) {
    if (strcmp(algoritmo, "CLOCK") != 0 && strcmp(algoritmo, "CLOCK-M") != 0) {
        log_debug(cpu_log_debug, "Algoritmo de reemplazo de caché no válido: %s", algoritmo);
        exit(EXIT_FAILURE);
    }

    cache.entradas = list_create();
    cache.cantidad_entradas = entradas;
    cache.algoritmo_reemplazo = strdup(algoritmo);
    pthread_mutex_init(&cache.mutex, NULL);
    cache.puntero_clock = 0;

    log_debug(cpu_log_debug, "Caché de páginas inicializada - Entradas: %d, Algoritmo: %s", entradas, algoritmo);
    return;
}

void cache_destroy() {
    pthread_mutex_lock(&cache.mutex);

    for (int i = 0; i < list_size(cache.entradas); i++)
    {
        t_entrada_cache *entrada = list_get(cache.entradas, i);
        free(entrada->contenido);
        free(entrada);
    }
    list_destroy(cache.entradas);
    free(cache.algoritmo_reemplazo);

    pthread_mutex_unlock(&cache.mutex);
    pthread_mutex_destroy(&cache.mutex);

    log_debug(cpu_log_debug, "Caché de páginas destruida correctamente");
    return;
}

//Algoritmos

int cache_encontrar_victima_clock_m() {
    pthread_mutex_lock(&cache.mutex);
    int entradas = cache.cantidad_entradas;

    //Vuelta 1: r=0 m=0
    for (int i = 0; i < entradas; i++) {
        t_entrada_cache *entrada = list_get(cache.entradas, cache.puntero_clock);
        if (!entrada->referencia && !entrada->modificada) {
            int victima = cache.puntero_clock;
            cache.puntero_clock = (cache.puntero_clock + 1) % entradas;
            pthread_mutex_unlock(&cache.mutex);
            return victima;
        }
        cache.puntero_clock = (cache.puntero_clock + 1) % entradas;
    }

    //Vuelta 2: r=0 m=1, limpiar r=1
    for (int i = 0; i < entradas; i++) {
        t_entrada_cache *entrada = list_get(cache.entradas, cache.puntero_clock);

        if (!entrada->referencia && entrada->modificada) {
            int victima = cache.puntero_clock;
            cache.puntero_clock = (cache.puntero_clock + 1) % entradas;
            pthread_mutex_unlock(&cache.mutex);
            return victima;
        }
        else if (entrada->referencia) {
            entrada->referencia = false;  //solo limpiar, no evaluar
        }

        cache.puntero_clock = (cache.puntero_clock + 1) % entradas;
    }

    //Vuelta 3: r=0 m=0
    for (int i = 0; i < entradas; i++) {
        t_entrada_cache *entrada = list_get(cache.entradas, cache.puntero_clock);
        if (!entrada->referencia && !entrada->modificada) {
            int victima = cache.puntero_clock;
            cache.puntero_clock = (cache.puntero_clock + 1) % entradas;
            pthread_mutex_unlock(&cache.mutex);
            return victima;
        }
        cache.puntero_clock = (cache.puntero_clock + 1) % entradas;
    }

    //Vuelta 4: r=0 m=1
    for (int i = 0; i < entradas; i++) {
        t_entrada_cache *entrada = list_get(cache.entradas, cache.puntero_clock);
        if (!entrada->referencia && entrada->modificada) {
            int victima = cache.puntero_clock;
            cache.puntero_clock = (cache.puntero_clock + 1) % entradas;
            pthread_mutex_unlock(&cache.mutex);
            return victima;
        }
        cache.puntero_clock = (cache.puntero_clock + 1) % entradas;
    }

    pthread_mutex_unlock(&cache.mutex);
    return -1;
}

int cache_encontrar_victima_clock() {
    
    pthread_mutex_lock(&cache.mutex);
    int entradas = cache.cantidad_entradas;

    for (int i = 0; i < entradas * 2; i++)
    {
        t_entrada_cache *entrada = list_get(cache.entradas, cache.puntero_clock);

        if (!entrada->referencia){
            pthread_mutex_unlock(&cache.mutex);
            return cache.puntero_clock;
        }

        entrada->referencia = false;
        cache.puntero_clock = (cache.puntero_clock + 1) % entradas;
    }

    pthread_mutex_unlock(&cache.mutex);

    return -1;
}

//Operaciones básicas
char *cache_leer_entrada(uint32_t pid, uint32_t pagina, uint32_t tamanio, uint32_t dir_logica) {

    t_entrada_cache* entrada = cache_buscar_entrada(pid, pagina, dir_logica);

    pthread_mutex_lock(&cache.mutex);
    if (entrada == NULL) {     
        pthread_mutex_unlock(&cache.mutex);
        return NULL;
    }
    entrada->referencia = true;

    char* valor_leido = malloc(tamanio + 1); 
    strncpy(valor_leido, entrada->contenido, tamanio);
    valor_leido[tamanio] = '\0'; 
    
    pthread_mutex_unlock(&cache.mutex);

    return valor_leido;    
}

void cache_almacenar_pagina(uint32_t pid, uint32_t pagina, uint32_t dir_fisica, uint32_t dir_logica) {
    
    if (list_size(cache.entradas) < cache.cantidad_entradas) {
        cache_agregar_entrada(pid, pagina, dir_fisica, dir_logica);
    } else {
        cache_reemplazar_entrada(pid, pagina, dir_fisica, dir_logica);
    }

    //LOG OBLIGATORIO
    log_info(cpu_log, "PID: %d - Cache Add - Pagina: %d", pid, pagina);
    return;
}

void cache_agregar_entrada(uint32_t pid, uint32_t pagina, uint32_t dir_fisica, uint32_t dir_logica) {
    
    char* contenido = cache_solicitar_pagina_a_memoria(pid, dir_fisica, dir_logica);

    t_entrada_cache *nueva = malloc(sizeof(t_entrada_cache));

    pthread_mutex_lock(&cache.mutex);
    nueva->pid = pid;
    nueva->pagina = pagina;
    nueva->contenido = strdup(contenido);
    nueva->modificada = false;
    nueva->referencia = true;
    nueva->dir_logica = dir_logica;

    list_add(cache.entradas, nueva);

    pthread_mutex_unlock(&cache.mutex);
    return;
}

void cache_reemplazar_entrada(uint32_t pid, uint32_t pagina, uint32_t dir_fisica, uint32_t dir_logica) {
    int indice_victima;

    if (strcmp(cache.algoritmo_reemplazo, "CLOCK") == 0) {
        indice_victima = cache_encontrar_victima_clock();
    }
    if (strcmp(cache.algoritmo_reemplazo, "CLOCK-M") == 0) {
        indice_victima = cache_encontrar_victima_clock_m();
    }

    log_debug(cpu_log_debug, "Victima %d", indice_victima);

    if (indice_victima == -1) {
        log_debug(cpu_log_debug, "Los algoritmos no encontraron víctima");
        return;
    }

    pthread_mutex_lock(&cache.mutex);
    t_entrada_cache *victima = list_get(cache.entradas, indice_victima);
    pthread_mutex_unlock(&cache.mutex);
    
    if (victima->modificada) { 
        pthread_mutex_lock(&cache.mutex);
        uint32_t pid_victima = victima->pid;
        pthread_mutex_unlock(&cache.mutex);

        cache_escribir_entrada_a_memoria(pid_victima, victima);
    }

    pthread_mutex_lock(&cache.mutex);
    uint32_t pag_remplazo = victima->pagina;
    pthread_mutex_unlock(&cache.mutex);

    free(victima->contenido);
    free(victima);

    char* contenido_nuevo = cache_solicitar_pagina_a_memoria(pid, dir_fisica, dir_logica);

    pthread_mutex_lock(&cache.mutex);
    t_entrada_cache *nueva = malloc(sizeof(t_entrada_cache));
    nueva->pid = pid;
    nueva->pagina = pagina;
    nueva->contenido = strdup(contenido_nuevo);
    nueva->modificada = false;
    nueva->referencia = true;
    nueva->dir_logica = dir_logica;

    list_replace(cache.entradas, indice_victima, nueva);
    log_debug(cpu_log_debug, "PID: %d - Cache Replace - Pagina: %d --> %d", pid, pag_remplazo, pagina);

    pthread_mutex_unlock(&cache.mutex);
    return;
}

//Modularización
t_entrada_cache *cache_buscar_entrada(uint32_t pid, uint32_t pagina, uint32_t dir_logica) {

    pthread_mutex_lock(&cache.mutex);
    for (int i = 0; i < list_size(cache.entradas); i++) {
        t_entrada_cache *entrada = list_get(cache.entradas, i);

        if (entrada->pid == pid && entrada->pagina == pagina) {
            // Log Obligatorio
            log_info(cpu_log, "PID: %d - Cache HIT - Página: %d", pid, pagina); 
            pthread_mutex_unlock(&cache.mutex);
            return entrada;
        }
    }
    // Log Obligatorio
    log_info(cpu_log, "PID: %d - Cache MISS - Página: %d", pid, pagina); 
    pthread_mutex_unlock(&cache.mutex);

    uint32_t dir_fisica = traducir_direccion(dir_logica, pid);
    if (dir_fisica == -1) {
        return; 
    }

    cache_almacenar_pagina(pid, pagina, dir_fisica, dir_logica);   

    pthread_mutex_lock(&cache.mutex);
    for (int i = 0; i < list_size(cache.entradas); i++) {
        t_entrada_cache *entrada = list_get(cache.entradas, i);

        if (entrada->pid == pid && entrada->pagina == pagina) {
            pthread_mutex_unlock(&cache.mutex);
            return entrada;
        }
    }
    pthread_mutex_unlock(&cache.mutex);

    return NULL;
}

void cache_limpiar_por_proceso(uint32_t pid) {
    pthread_mutex_lock(&cache.mutex);

    for (int i = list_size(cache.entradas) - 1; i >= 0; i--) {
        t_entrada_cache *entrada = list_get(cache.entradas, i);

        if (entrada->pid == pid) {
            if (entrada->modificada) {
                cache_escribir_entrada_a_memoria(pid, entrada);
            }

            free(entrada->contenido);
            free(entrada);
            list_remove(cache.entradas, i);
        }
    }

    pthread_mutex_unlock(&cache.mutex);
    return;
}


//Con Memoria
char *cache_solicitar_pagina_a_memoria(uint32_t pid, uint32_t dir_fisica, uint32_t dir_logica){
    
    uint32_t desplazamiento = dir_logica % config_paginacion.tam_pagina;

    uint32_t dir = dir_fisica -desplazamiento;

    t_buffer *buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pid);
    cargar_uint32_buffer(buffer, dir);
    cargar_uint32_buffer(buffer, config_paginacion.tam_pagina);

    t_paquete *paquete = crear_paquete(OPCODE_LEER_PAGINA, buffer);
    enviar_paquete(paquete, fd_memoria);
    destruir_paquete(paquete);

    t_paquete *respuesta = recibir_paquete(fd_memoria);
    if (respuesta == NULL || respuesta->codigo_operacion != OPCODE_VALOR_PAGINA) {
        if (respuesta) destruir_paquete(respuesta);
        return NULL;
    }

    char *contenido = extraer_string_buffer(respuesta->buffer);
    destruir_paquete(respuesta);
    return contenido;
}

void cache_escribir_entrada_a_memoria(uint32_t pid, t_entrada_cache* entrada) {
    
    pthread_mutex_lock(&cache.mutex);
    uint32_t dir_log = entrada->dir_logica;
    pthread_mutex_unlock(&cache.mutex);

    uint32_t dir_fisica = traducir_direccion(dir_log, pid);

     if (dir_fisica == -1) {
        return; 
    }

    uint32_t desplazamiento = dir_log % config_paginacion.tam_pagina;

    uint32_t dir = dir_fisica -desplazamiento;

    t_buffer *buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pid);
    cargar_uint32_buffer(buffer, dir);
    pthread_mutex_lock(&cache.mutex);
    cargar_bytes_buffer(buffer, entrada->contenido, config_paginacion.tam_pagina);
    pthread_mutex_unlock(&cache.mutex);

    t_paquete *paquete = crear_paquete(OPCODE_ACTUALIZAR_PAGINA, buffer);
    enviar_paquete(paquete, fd_memoria);
    destruir_paquete(paquete);

    pthread_mutex_lock(&cache.mutex);
    entrada->modificada = false;
    pthread_mutex_unlock(&cache.mutex);

    t_paquete* respuesta = recibir_paquete(fd_memoria);

    if(respuesta && respuesta->codigo_operacion == RESPUESTA_ACTUALIZAR_PAGINA){
        destruir_paquete(respuesta);
    } 

    // Log obligatotio
    log_info(cpu_log, "PID: %d - Memory Update - Página: %d", pid, entrada->pagina);
    return;
}


void cache_actualizar_memoria(uint32_t pid) {
    pthread_mutex_lock(&cache.mutex);

    for (int i = 0; i < list_size(cache.entradas); i++) {
        t_entrada_cache *entrada = list_get(cache.entradas, i);

        if (entrada->modificada && entrada->pid == pid) {
            cache_escribir_entrada_a_memoria(pid, entrada);
        }
    }

    pthread_mutex_unlock(&cache.mutex);
    return;
}