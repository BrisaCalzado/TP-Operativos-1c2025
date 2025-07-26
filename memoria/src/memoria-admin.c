#include "memoria-admin.h"

#define OP_INIT_PROCESO 1
#define OP_FINALIZAR_PROCESO 2

void* atender_memoria_cliente(void* fd_ptr) {
    int fd = *(int*)fd_ptr;
    free(fd_ptr);

    log_debug(memoria_log_debug, "Esperando handshake...");
    t_paquete* handshake = recibir_paquete(fd);

    if (!handshake) {
        log_warning(memoria_log_debug, "Cliente desconectado antes de handshake.");
        close(fd);
        return NULL;
    }

    switch (handshake->codigo_operacion) {
        case HANDSHAKE_KERNEL:
            log_info(memoria_log, "## Kernel Conectado - FD del socket:%d", fd);//obligatorio
            destruir_paquete(handshake);
            atender_memoria_kernel(fd); // Atender la sesión efímera de Kernel (cierra el fd adentro)
            break;
        case HANDSHAKE_CPU:
            log_debug(memoria_log_debug, "Cliente identificado: CPU (fd=%d)", fd);
    
            //destruir_paquete(handshake);
            //atender_memoria_cpu(fd); // Atender la sesión persistente de CPU (no cierra el fd, puede quedar abierta)
            atender_memoria_cpu(fd, handshake);
            break;
        default:
            log_warning(memoria_log_debug, "Cliente con handshake desconocido (fd=%d)", fd);
            destruir_paquete(handshake);
            close(fd);
            break;
    }
    return NULL;
    }

void enviar_respuesta_simple(int fd, int codigo_op, uint32_t ok) {
    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, ok);
    t_paquete* respuesta = crear_paquete(codigo_op, buffer);
    log_debug(memoria_log_debug, "Respuesta enviada a Kernel - Código: %d - Resultado: %d", codigo_op, ok);
    enviar_paquete(respuesta, fd);
    destruir_paquete(respuesta);
}
bool hay_espacio(uint32_t tamanio_proceso) {
    uint32_t paginas_necesarias = (tamanio_proceso + TAM_PAGINA - 1) / TAM_PAGINA; // redondeo hacia arriba
    log_debug(memoria_log_debug, "TAMANIO: %d,  pagnecesarias %d", tamanio_proceso, paginas_necesarias);
    uint32_t frames_libres = 0;

    if (memoria_global->frames == NULL) {
        log_error(memoria_log_debug, "tabla de frames no inicializada.");
        return false;
    }
    pthread_mutex_lock(&memoria_global->mutex);
    for (int i = 0; i <  memoria_global->frames_totales; i++) {
        if (!memoria_global->frames[i].ocupado) {
            frames_libres++;
            if (frames_libres >= paginas_necesarias) {
                pthread_mutex_unlock(&memoria_global->mutex);
                return true; // hay suficiente
            }
       
        }
    //log_debug(memoria_log_debug, "frame libres: %u, f totales %u", frames_libres, memoria_global->frames_totales);
    }
    pthread_mutex_unlock(&memoria_global->mutex);
    return false; // no hay suficiente
}

void cargar_instrucciones(t_proceso_memoria* proceso, const char* path) {
    FILE* archivo = fopen(path, "r");
    if (archivo == NULL) {
        log_debug(memoria_log_debug, "No se pudo abrir el archivo de pseudocódigo en: %s", path);
        proceso->instrucciones = NULL;
        proceso->cantidad_instrucciones = 0;
        return;
    }

    // Lista temporal para acumular las líneas
    t_list* lista_instrucciones = list_create();
    char* linea = NULL;
    size_t len = 0;

    while (getline(&linea, &len, archivo) != -1) {
        // Eliminar salto de línea si existe
        linea[strcspn(linea, "\r\n")] = 0;
        list_add(lista_instrucciones, strdup(linea));
    }

    fclose(archivo);
    free(linea);

    // Convertir la lista a array
    proceso->cantidad_instrucciones = list_size(lista_instrucciones);
    proceso->instrucciones = malloc(sizeof(char*) * proceso->cantidad_instrucciones);
    if (!proceso->instrucciones && proceso->cantidad_instrucciones > 0) {
        log_error(memoria_log_debug, "No se pudo reservar memoria para el array de instrucciones.");
        proceso->cantidad_instrucciones = 0;
        list_destroy(lista_instrucciones);
        return;
    }

    for (int i = 0; i < proceso->cantidad_instrucciones; i++) {
        proceso->instrucciones[i] = list_get(lista_instrucciones, i);
    }

    list_destroy(lista_instrucciones); // No libera strings, porque ya las copiamos
}
t_tabla_pagina* buscar_tabla_raiz(uint32_t pid) {
    t_proceso_memoria* proceso = buscar_proceso(pid);
    if (!proceso) return NULL;
    return proceso->tabla_raiz;
}

t_tabla_pagina* crear_tabla_pagina_nivel(int nivel_actual, int niveles_totales) {
    t_tabla_pagina* tabla = malloc(sizeof(t_tabla_pagina));
    tabla->entradas = malloc(sizeof(t_entrada_tabla_paginas) * ENTRADAS_POR_TABLA);

    for (int i = 0; i < ENTRADAS_POR_TABLA; i++) {
        tabla->entradas[i].presente = false;
        tabla->entradas[i].modificada = false;
        tabla->entradas[i].frame = -1;
        tabla->entradas[i].swap_offset = -1;
        tabla->entradas[i].swap_offset_anterior = -1;

        if (nivel_actual < niveles_totales - 1) {
            tabla->entradas[i].subtabla = crear_tabla_pagina_nivel(nivel_actual + 1, niveles_totales);
        } else {
            tabla->entradas[i].subtabla = NULL;
        }
    }

    return tabla;
}

void liberar_tabla_pagina_nivel(t_tabla_pagina* tabla, int nivel_actual, int niveles_totales) {
    if (!tabla) return;
    for (int i = 0; i < ENTRADAS_POR_TABLA; i++) {
        if (nivel_actual + 1 < niveles_totales && tabla->entradas[i].subtabla) {
            liberar_tabla_pagina_nivel(tabla->entradas[i].subtabla, nivel_actual + 1, niveles_totales);
        }
    }
    free(tabla->entradas);
    free(tabla);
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

t_proceso_memoria* buscar_proceso(uint32_t pid) {
    t_proceso_memoria* resultado = NULL;
    pthread_mutex_lock(&memoria_global->mutex_procesos);
    for (int i = 0; i < list_size(memoria_global->procesos); i++) {
        t_proceso_memoria* proceso = list_get(memoria_global->procesos, i);
        if (proceso->pid == pid) {
            resultado = proceso;
            break;
        }
    }
    pthread_mutex_unlock(&memoria_global->mutex_procesos);
    return resultado;
}



void leer_memoria(uint32_t pid, uint32_t direccion_fisica, size_t tamanio, void* destino) {
    // Validación de memoria y proceso
    if (!memoria_global || !memoria_global->espacio_usuario) {
        log_error(memoria_log_debug, "[leer_memoria] Memoria física no inicializada");
        return;
    }

    t_proceso_memoria* proceso = buscar_proceso(pid);
    if (!proceso) {
        log_error(memoria_log_debug, "[leer_memoria] Proceso PID %u no encontrado", pid);
        return;
    }

    // Verificar límites de memoria física
    if (direccion_fisica + tamanio > TAM_MEMORIA) {
        log_error(memoria_log_debug, "[leer_memoria] Lectura fuera de rango. PID:%u Direccion:%u Tamaño:%zu",
            pid, direccion_fisica, tamanio);
        return;
    }

    // Simular retardo de acceso a memoria
    if (RETARDO_MEMORIA > 0) usleep(RETARDO_MEMORIA * 1000);

    // Copiar de la memoria física al buffer destino
    memcpy(destino, (uint8_t*)memoria_global->espacio_usuario + direccion_fisica, tamanio);

    // Log obligatorio de acceso
    log_info(memoria_log, "## PID: %u - Lectura - Dir. Física: %u - Tamaño: %zu",
        pid, direccion_fisica, tamanio);

    // Métrica de lectura por proceso
    proceso->lecturas_mem++;
}

// Valida que [direccion_fisica, direccion_fisica+tamanio) esté dentro del espacio de usuario
static bool validar_rango_memoria(uint32_t direccion_fisica, size_t tamanio) {
    if ((direccion_fisica + tamanio) > (uint32_t)TAM_MEMORIA) return false;
    return true;
}

// Función principal para escribir en memoria física simulada
bool escribir_memoria(uint32_t pid, uint32_t direccion_fisica, void* datos, size_t tamanio) {
    if (datos == NULL || tamanio == 0) {
        log_error(memoria_log_debug, "PID: %u - Error de escritura: datos nulos o tamanio 0", pid);
        return false;
    }

    pthread_mutex_lock(&memoria_global->mutex);

    // Buscar proceso y validar existencia
    t_proceso_memoria* proceso = buscar_proceso(pid);
    if (!proceso) {
        pthread_mutex_unlock(&memoria_global->mutex);
        log_error(memoria_log_debug, "PID: %u - Error de escritura: proceso no encontrado", pid);
        return false;
    }

    // Validar rango de memoria
    if (!validar_rango_memoria(direccion_fisica, tamanio)) {
        pthread_mutex_unlock(&memoria_global->mutex);
        log_error(memoria_log, "PID: %u - Error de escritura: dirección fuera de rango (%u, %zu)", pid, direccion_fisica, tamanio);
        return false;
    }

    // Log obligatorio (nivel INFO)
    log_info(memoria_log, "## PID: %u - Escritura - Dir. Física: %u - Tamaño: %zu",
        pid, direccion_fisica, tamanio
    );

    // Realizar la escritura
    memcpy(memoria_global->espacio_usuario + direccion_fisica, datos, tamanio);

    // Actualizar métrica del proceso
    proceso->escrituras_mem++;

    pthread_mutex_unlock(&memoria_global->mutex);
    return true;
}


t_entrada_tabla_paginas* buscar_o_crear_entrada_tabla(t_tabla_pagina* tabla_raiz, uint32_t nro_pagina) {
    t_tabla_pagina* actual = tabla_raiz;
    uint32_t indices[CANTIDAD_NIVELES];

    // Descomponer nro_pagina en índices para cada nivel
    uint32_t resto = nro_pagina;
    for (int nivel = CANTIDAD_NIVELES - 1; nivel >= 0; nivel--) {
        indices[nivel] = resto % ENTRADAS_POR_TABLA;
        resto = resto / ENTRADAS_POR_TABLA;
    }

    for (int nivel = 0; nivel < CANTIDAD_NIVELES - 1; nivel++) {
        uint32_t idx = indices[nivel];
        if (!actual->entradas[idx].subtabla) {
            // Crear subtabla si no existe
            actual->entradas[idx].subtabla = malloc(sizeof(t_tabla_pagina));
            actual->entradas[idx].subtabla->entradas = calloc(ENTRADAS_POR_TABLA, sizeof(t_entrada_tabla_paginas));
            for (int j = 0; j < ENTRADAS_POR_TABLA; j++) {
                actual->entradas[idx].subtabla->entradas[j].frame = -1;
                actual->entradas[idx].subtabla->entradas[j].presente = false;
                actual->entradas[idx].subtabla->entradas[j].modificada = false;
                actual->entradas[idx].subtabla->entradas[j].swap_offset = -1;
                actual->entradas[idx].subtabla->entradas[j].swap_offset_anterior = -1;
                actual->entradas[idx].subtabla->entradas[j].subtabla = NULL;
            }
        }
        actual = actual->entradas[idx].subtabla;
    }
    return &actual->entradas[indices[CANTIDAD_NIVELES - 1]];
}