#include <memoria-admin.h>
//preguntar dsp si fusionar memprincipal con mem system
/* t_memoria_system* inicializar_memoria_system(t_config_memoria* config) {
    t_memoria_system* sistema = malloc(sizeof(t_memoria_system));
    if (!sistema) {
        perror("No se pudo alocar memoria para el sistema");
        exit(EXIT_FAILURE);
    }

    sistema->memoria_principal = crear_memoria_principal(config); // función ya definida
    sistema->procesos = list_create(); // lista de procesos activa (t_proceso_memoria*)
    pthread_mutex_init(&sistema->mutex, NULL); // inicializar mutex

    return sistema;
} */

void* atender_memoria_cliente(void* fd_ptr) {
    int fd = *(int*)fd_ptr;
    free(fd_ptr);

    log_info(memoria_log, "Esperando handshake...");
    t_paquete* handshake = recibir_paquete(fd);

    if (!handshake) {
        log_warning(memoria_log, "Cliente desconectado antes de handshake.");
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
            log_info(memoria_log, "Cliente identificado: CPU (fd=%d)", fd);
            //destruir_paquete(handshake);
            //atender_memoria_cpu(fd); // Atender la sesión persistente de CPU (no cierra el fd, puede quedar abierta)
            atender_memoria_cpu(fd, handshake);
            break;
        default:
            log_warning(memoria_log, "Cliente con handshake desconocido (fd=%d)", fd);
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
    log_info(memoria_log, "Respuesta enviada a Kernel - Código: %d - Resultado: %d", codigo_op, ok);
    enviar_paquete(respuesta, fd);
    destruir_paquete(respuesta);
}
bool hay_espacio(uint32_t tamanio_proceso) {
    uint32_t paginas_necesarias = (tamanio_proceso + TAM_PAGINA - 1) / TAM_PAGINA; // redondeo hacia arriba
    uint32_t frames_libres = 0;
    if (bitmap_frames == NULL) {
    log_error(memoria_log_debug, "bitmap_frames no inicializado.");
    return false;
    }
    for (int i = 0; i < CANTIDAD_FRAMES; i++) {
        if (!bitmap_frames[i]) {
            frames_libres++;
            if (frames_libres >= paginas_necesarias) {
                return true; // hay suficiente
            }
        }
    }

    return false; // no hay suficiente
}



void cargar_instrucciones(t_proceso_memoria* proceso, const char* path) {
    FILE* archivo = fopen(path, "r");
    if (archivo == NULL) {
        log_error(memoria_log, "No se pudo abrir el archivo de pseudocódigo en: %s", path);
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

    for (int i = 0; i < proceso->cantidad_instrucciones; i++) {
        proceso->instrucciones[i] = list_get(lista_instrucciones, i);
    }

    list_destroy(lista_instrucciones); // No libera strings, porque ya las copiamos
}

t_tabla_pagina* crear_tabla_pagina_nivel(int nivel_actual, int niveles_totales) {
    t_tabla_pagina* tabla = malloc(sizeof(t_tabla_pagina));
    tabla->entradas = malloc(sizeof(t_entrada_tabla_paginas) * ENTRADAS_POR_TABLA);

    for (int i = 0; i < ENTRADAS_POR_TABLA; i++) {
        tabla->entradas[i].presente = false;
        tabla->entradas[i].modificada = false;
        tabla->entradas[i].frame = -1;
        tabla->entradas[i].swap_offset = -1;

        if (nivel_actual < niveles_totales - 1) {
            tabla->entradas[i].subtabla = crear_tabla_pagina_nivel(nivel_actual + 1, niveles_totales);
        } else {
            tabla->entradas[i].subtabla = NULL;
        }
    }

    return tabla;
}

t_proceso_memoria* buscar_proceso(uint32_t pid) {
    for (int i = 0; i < list_size(memoria_global->procesos); ++i) {
        t_proceso_memoria* proc = list_get(memoria_global->procesos, i);
        if (proc->pid == pid)
            return proc;
    }
    return NULL;
}

/* void cargar_instrucciones(t_memoria* memoria, int pid, const char* filename) {
    FILE* file = fopen(filename, "r");
    if (!file) {
        log_error(memoria_log, "Error al abrir archivo");
        return;
    }

    // Contar líneas de instrucciones
    int lineas = 0;
    char caracter;
    while ((caracter = fgetc(file)) != EOF) {
        if (caracter == '\n') lineas++;
    }
    rewind(file);

    // Almacenar instrucciones
    t_proceso p;
    p.pid = pid;
    p.instrucciones = malloc(lineas * sizeof(char*));
    p.cantidad_instrucciones = lineas;

    char buffer[256];
    for (int i = 0; i < lineas; i++) {
        fgets(buffer, sizeof(buffer), file);
        buffer[strcspn(buffer, "\n")] = '\0';  
        p.instrucciones[i] = strdup(buffer);
    }

    // Agregar proceso a la memoria
    memoria->procesos = realloc(memoria->procesos, (memoria->cantidad_procesos + 1) * sizeof(t_proceso));
    memoria->procesos[memoria->cantidad_procesos] = p;
    memoria->cantidad_procesos++;

    fclose(file);
}

char** obtener_instrucciones(t_memoria* memoria, int pid, int* cantidad) {
    for (int i = 0; i < memoria->cantidad_procesos; i++) {
        if (memoria->procesos[i].pid == pid) {
            *cantidad = memoria->procesos[i].cantidad_instrucciones;
            return memoria->procesos[i].instrucciones;
        }
    }
    *cantidad = 0;
    return NULL;
}

int obtener_espacio_libre(t_memoria* memoria) {
    return memoria->espacio_libre;
} */

