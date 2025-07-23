#include <cpu-paginacion.h>

t_cache cache;

// Inicialización y destrucción
void cache_init(uint32_t entradas, const char *algoritmo) {
    if (strcmp(algoritmo, "CLOCK") != 0 && strcmp(algoritmo, "CLOCK-M") != 0)
    {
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

// Algoritmos

int cache_encontrar_victima_clock_m(){
    
    pthread_mutex_lock(&cache.mutex);
    int entradas = cache.cantidad_entradas;

    // Vuelta 1: Buscar 00
    for (int i = 0; i < entradas; i++)
    {
        t_entrada_cache *entrada = list_get(cache.entradas, cache.puntero_clock);
        if (!entrada->referencia && !entrada->modificada) {
            pthread_mutex_unlock(&cache.mutex);
            return cache.puntero_clock;
        }
        cache.puntero_clock = (cache.puntero_clock + 1) % entradas;
    }

    // Vuelta 2: Buscar 01, limpiar si referencia == 1 (pero no evaluar si es víctima)
    for (int i = 0; i < entradas; i++)
    {
        t_entrada_cache *entrada = list_get(cache.entradas, cache.puntero_clock);

        if (!entrada->referencia && entrada->modificada) {
            pthread_mutex_unlock(&cache.mutex);
            return cache.puntero_clock;
        }

        if (entrada->referencia) {
            entrada->referencia = false; // solo limpio, no evalúo nada
        }

        cache.puntero_clock = (cache.puntero_clock + 1) % entradas;
    }

    // Vuelta 3: Buscar 00 nuevamente
    for (int i = 0; i < entradas; i++)
    {
        t_entrada_cache *entrada = list_get(cache.entradas, cache.puntero_clock);
        if (!entrada->referencia && !entrada->modificada) {
            pthread_mutex_unlock(&cache.mutex);
            return cache.puntero_clock;
        }
        cache.puntero_clock = (cache.puntero_clock + 1) % entradas;
    }

    // Vuelta 4: Buscar 01 nuevamente (ya con referencias limpias)
    for (int i = 0; i < entradas; i++)
    {
        t_entrada_cache *entrada = list_get(cache.entradas, cache.puntero_clock);
        if (!entrada->referencia && entrada->modificada) {
            pthread_mutex_unlock(&cache.mutex);
            return cache.puntero_clock;
        }
        cache.puntero_clock = (cache.puntero_clock + 1) % entradas;
    }

    pthread_mutex_unlock(&cache.mutex);

    return -1; // No se encontró víctima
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

char *cache_leer_entrada(uint32_t pid, uint32_t pagina, uint32_t tamanio) {

    t_entrada_cache* entrada = cache_buscar_entrada(pid, pagina);

    pthread_mutex_lock(&cache.mutex);
    if (entrada == NULL)
    {
        // Log Obligatorio
        log_info(cpu_log, "PID: %d - Cache MISS - Página: %d", pid, pagina);    
        pthread_mutex_unlock(&cache.mutex);
        return NULL;
    }
    
    entrada->referencia = true; //Marcar uso para los algoritmos

     // Copiar solo los primeros 'tamanio' bytes
    char* valor_leido = malloc(tamanio + 1); // +1 para el '\0'
    strncpy(valor_leido, entrada->contenido, tamanio);
    valor_leido[tamanio] = '\0'; // Asegurar terminación

    // Log Obligatorio
    log_info(cpu_log, "PID: %d - Cache HIT - Página: %d", pid, pagina);
    
    pthread_mutex_unlock(&cache.mutex);

    return valor_leido;    
}

void cache_almacenar_pagina(uint32_t pid, uint32_t pagina, uint32_t dir_fisica, uint32_t dir_logica) {
    log_debug(cpu_log_debug, "dir fisica %d almacenar pagina", dir_fisica);
    
    // Agregar a caché
    if (list_size(cache.entradas) < cache.cantidad_entradas) {
        log_debug(cpu_log_debug, "agregando entrada");
        cache_agregar_entrada(pid, pagina, dir_fisica, dir_logica);
    } else {
        log_debug(cpu_log_debug, "reemplazando entrada");
        cache_reemplazar_entrada(pid, pagina, dir_fisica, dir_logica);
    }
    return;
}

void cache_agregar_entrada(uint32_t pid, uint32_t pagina, uint32_t dir_fisica, uint32_t dir_logica) {
    log_debug(cpu_log_debug, "dir fisica %d agregar entrada", dir_fisica);
    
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
    //LOG OBLIGATORIO
    log_info(cpu_log, "PID: %d - Cache Add - Pagina: %d", pid, pagina);

    pthread_mutex_unlock(&cache.mutex);
    return;
}

void cache_reemplazar_entrada(uint32_t pid, uint32_t pagina, uint32_t dir_fisica, uint32_t dir_logica) {
    int indice_victima;
    log_debug(cpu_log_debug, "dir fisica %d reemplazar entrada", dir_fisica);


    // Elegir algoritmo
    if (strcmp(cache.algoritmo_reemplazo, "CLOCK") == 0) {
        log_debug(cpu_log_debug, "buscando victima");
        indice_victima = cache_encontrar_victima_clock();
        log_debug(cpu_log_debug, "Victima %d", indice_victima);

    }
    if (strcmp(cache.algoritmo_reemplazo, "CLOCK-M") == 0) {
        log_debug(cpu_log_debug, "buscando victima");
        indice_victima = cache_encontrar_victima_clock_m();
        log_debug(cpu_log_debug, "Victima %d", indice_victima);
    }

    if (indice_victima == -1) {
        log_debug(cpu_log_debug, "Los algoritmos no encontraron víctima");
        return;
    }

    pthread_mutex_lock(&cache.mutex);
    t_entrada_cache *victima = list_get(cache.entradas, indice_victima);
    pthread_mutex_unlock(&cache.mutex);
    
    if (victima->modificada) { 
        log_debug(cpu_log_debug, "escribiendo entrada en memora");
        cache_escribir_entrada_a_memoria(victima->pid, victima);
    }

    free(victima->contenido);
    free(victima);
    
    log_debug(cpu_log_debug, "dir fisica %d reemplazar entrada 2", dir_fisica);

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
    log_debug(cpu_log_debug, "PID: %d - Cache Replace - Pagina: %d (Reemplazada)", pid, pagina);

    // avanzar ptro para la proxima búsqueda
    cache.puntero_clock = (cache.puntero_clock + 1) % cache.cantidad_entradas;
    pthread_mutex_unlock(&cache.mutex);
    return;
}

// Modularización

t_entrada_cache *cache_buscar_entrada(uint32_t pid, uint32_t pagina) {

    pthread_mutex_lock(&cache.mutex);
    for (int i = 0; i < list_size(cache.entradas); i++)
    {
        t_entrada_cache *entrada = list_get(cache.entradas, i);

        if (entrada->pid == pid && entrada->pagina == pagina)
        {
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


// Con Memoria

char *cache_solicitar_pagina_a_memoria(uint32_t pid, uint32_t dir_fisica, uint32_t dir_logica){
    
    uint32_t desplazamiento = dir_logica % config_paginacion.tam_pagina;

    uint32_t dir = dir_fisica -desplazamiento;

    log_debug(cpu_log_debug, "dir fisica %d solicitada a memoria", dir);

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
    
    uint32_t dir_fisica = traducir_direccion(entrada->dir_logica, pid);

    uint32_t desplazamiento = entrada->dir_logica % config_paginacion.tam_pagina;

    uint32_t dir = dir_fisica -desplazamiento;

    log_debug(cpu_log_debug, "dir fisica %d escrita a memoria", dir);

    t_buffer *buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pid);
    cargar_uint32_buffer(buffer, dir);
    cargar_bytes_buffer(buffer, entrada->contenido, config_paginacion.tam_pagina);

    t_paquete *paquete = crear_paquete(OPCODE_ACTUALIZAR_PAGINA, buffer);
    enviar_paquete(paquete, fd_memoria);
    destruir_paquete(paquete);

    pthread_mutex_lock(&cache.mutex);
    entrada->modificada = false;
    pthread_mutex_unlock(&cache.mutex);

    t_paquete* respuesta = recibir_paquete(fd_memoria);

    if(respuesta && respuesta->codigo_operacion == RESPUESTA_ACTUALIZAR_PAGINA){
        log_debug(cpu_log_debug, "pagina actualizada para PID %d", pid);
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
