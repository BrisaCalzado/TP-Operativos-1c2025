#include "memoria-admin.h"
#include "memoria-estructuras.h"
#include "memoria-swap.h"
#include "entrada-m.h"
#include <commons/collections/list.h>
#include <commons/log.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <pthread.h>

// Prototipos de funciones auxiliares si no están en un header
void recorrer_tabla_paginas_rec(t_tabla_pagina* tabla, int nivel, int* indices, void (*callback)(t_entrada_tabla_paginas*, int, int*, void*), void* ctx);
void log_metricas_proceso(uint32_t pid);

#define OP_INIT_PROCESO 1
#define OP_FINALIZAR_PROCESO 2

void* atender_memoria_cliente(void* fd_ptr) {
    int fd = *((int*)fd_ptr);
    free(fd_ptr);

    log_info(memoria_log, "## Kernel/CPU Conectado - FD del socket: %d", fd);

    while (1) {
        int codigo_op;
        ssize_t rta = recv(fd, &codigo_op, sizeof(int), MSG_WAITALL);
        if (rta <= 0) {
            log_info(memoria_log, "[MEMORIA] Cliente desconectado (fd %d)", fd);
            break;
        }

        switch (codigo_op) {
            case OP_INIT_PROCESO: {
                uint32_t tamanio_proceso;
                recv(fd, &tamanio_proceso, sizeof(uint32_t), MSG_WAITALL);
                log_info(memoria_log, "## Solicitud de creación de proceso - Tamaño: %u", tamanio_proceso);

                if (hay_espacio(tamanio_proceso)) {
                    enviar_respuesta_simple(fd, OP_INIT_PROCESO, 1);
                } else {
                    enviar_respuesta_simple(fd, OP_INIT_PROCESO, 0);
                }
                break;
            }
            case OP_FINALIZAR_PROCESO: {
                uint32_t pid;
                recv(fd, &pid, sizeof(uint32_t), MSG_WAITALL);
                log_info(memoria_log, "## PID: %u - Proceso Destruido", pid);
                finalizar_proceso_en_memoria(pid);
                enviar_respuesta_simple(fd, OP_FINALIZAR_PROCESO, 1);
                break;
            }
            default:
                log_warning(memoria_log, "[MEMORIA] Código de operación desconocido: %d", codigo_op);
                break;
        }
    }
    close(fd);
    return NULL;
}

void enviar_respuesta_simple(int fd, int codigo_op, uint32_t ok) {
    send(fd, &codigo_op, sizeof(int), 0);
    send(fd, &ok, sizeof(uint32_t), 0);
    log_info(memoria_log, "[MEMORIA] Enviada respuesta simple (fd=%d, codigo_op=%d, ok=%u)", fd, codigo_op, ok);
}

bool hay_espacio(uint32_t tamanio_proceso) {
    int frames_requeridos = (tamanio_proceso + TAM_PAGINA - 1) / TAM_PAGINA;
    pthread_mutex_lock(&memoria_global->mutex);
    int libres = memoria_global->frames_libres;
    pthread_mutex_unlock(&memoria_global->mutex);

    log_info(memoria_log, "[MEMORIA] Consulta espacio - Proceso requiere %d frames, libres: %d", frames_requeridos, libres);
    return frames_requeridos <= libres;
}

t_tabla_pagina* crear_tabla_pagina_nivel(int nivel_actual, int niveles_totales) {
    t_tabla_pagina* tabla = malloc(sizeof(t_tabla_pagina));
    if (!tabla) {
        perror("No se pudo alocar memoria para la tabla de páginas");
        exit(EXIT_FAILURE);
    }

    tabla->entradas = malloc(sizeof(t_entrada_tabla_paginas) * ENTRADAS_POR_TABLA);
    if (!tabla->entradas) {
        perror("No se pudo alocar memoria para las entradas de la tabla");
        free(tabla);
        exit(EXIT_FAILURE);
    }

    for (int i = 0; i < ENTRADAS_POR_TABLA; i++) {
        tabla->entradas[i].frame = -1;
        tabla->entradas[i].presente = false;
        tabla->entradas[i].modificada = false;
        tabla->entradas[i].swap_offset = -1;
        if (nivel_actual + 1 < niveles_totales) {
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

t_proceso_memoria* buscar_proceso(uint32_t pid) {
    for (int i = 0; i < list_size(memoria_global->procesos); i++) {
        t_proceso_memoria* proceso = list_get(memoria_global->procesos, i);
        if (proceso->pid == pid) {
            return proceso;
        }
    }
    return NULL;
}

bool finalizar_proceso_en_memoria(uint32_t pid) {
    int index = -1;
    for (int i = 0; i < list_size(memoria_global->procesos); i++) {
        t_proceso_memoria* proceso = list_get(memoria_global->procesos, i);
        if (proceso->pid == pid) {
            index = i;
            break;
        }
    }
    if (index == -1) return false; // No encontrado

    t_proceso_memoria* proceso = list_remove(memoria_global->procesos, index);

    if (proceso != NULL) {
        // 1. Liberar todos los frames en RAM y slots de swap usados por el proceso
        int* indices = calloc(CANTIDAD_NIVELES, sizeof(int));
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
        bitmap_frames[entrada->frame] = false;
        entrada->presente = false;
        entrada->frame = -1;
    }
    if (entrada->swap_offset != -1) {
        bitmap_swap[entrada->swap_offset] = false;
        entrada->swap_offset = -1;
    }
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

