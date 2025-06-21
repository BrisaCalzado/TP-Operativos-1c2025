#include <memoria-admin.h>
#include "memoria-estructuras.h"
#include "memoria-swap.h"
#include "entrada-m.h"
#include <commons/collections/list.h>
#include <commons/log.h>
#include <stdlib.h>
#include "entrada-m.h"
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

// Busca un proceso por su PID
t_proceso_memoria* buscar_proceso(uint32_t pid) {
    for (int i = 0; i < list_size(lista_global_procesos); i++) {
        t_proceso_memoria* proc = list_get(lista_global_procesos, i);
        if (proc->pid == pid) {
            return proc;
        }
    }
    return NULL;
}

// Loguea las métricas del proceso usando solo los campos existentes
void log_metricas_proceso(uint32_t pid) {
    t_proceso_memoria* proc = buscar_proceso(pid);
    if (!proc) {
        log_warning(memoria_log, "No se encontraron métricas para el proceso PID %u", pid);
        return;
    }
    log_info(memoria_log, "[MÉTRICAS] PID: %u | Accesos tabla: %d | Instrucciones solicitadas: %d | Bajadas swap: %d | Subidas a MP: %d | Lecturas MP: %d | Escrituras MP: %d",
            proc->pid,
            proc->accesos_tabla_paginas,
            proc->instrucciones_solicitadas,
            proc->bajadas_swap,
            proc->subidas_mem_prin,
            proc->lecturas_mem,
            proc->escrituras_mem);
}

// Libera estructuras de memoria asociadas al proceso
void liberar_recursos_memoria(t_proceso_memoria* proceso) {
    if (!proceso) return;
    liberar_tabla_nivel(proceso->tabla_raiz, 0, CANTIDAD_NIVELES, ENTRADAS_POR_TABLA);

    // Liberar instrucciones
    if (proceso->instrucciones) {
        for (int i = 0; i < proceso->cantidad_instrucciones; i++) {
            free(proceso->instrucciones[i]);
        }
        free(proceso->instrucciones);
    }
    // Otros recursos si los hubiera...
}

// Libera recursos de swap asociados al proceso
void liberar_swap_proceso(t_proceso_memoria* proceso) {
    if (!proceso) return;
    if (proceso->swap_slot != -1) {
        liberar_slot_swap(proceso->swap_slot);
        log_info(memoria_log, "[Swap] Liberando recursos swap para PID %u (slot %d)", proceso->pid, proceso->swap_slot);
    }
}

// Remueve el proceso de la lista global y libera la estructura
void remover_proceso_lista_global(uint32_t pid) {
    for (int i = 0; i < list_size(lista_global_procesos); i++) {
        t_proceso_memoria* proc = list_get(lista_global_procesos, i);
        if (proc->pid == pid) {
            list_remove(lista_global_procesos, i);
            free(proc); // La estructura principal, el resto ya fue liberado
            log_info(memoria_log, "[Lista Global] Proceso %u removido y estructura liberada", pid);
            return;
        }
    }
    log_warning(memoria_log, "Intento de remover proceso inexistente PID %u", pid);
}

// Función principal: Finaliza el proceso y libera todos los recursos
bool finalizar_proceso_en_memoria(uint32_t pid) {
    t_proceso_memoria* proceso = buscar_proceso(pid);
    if (!proceso) {
        log_error(memoria_log, "No se encontró el proceso con PID %u para finalizar.", pid);
        return false;
    }

    log_metricas_proceso(pid);
    liberar_recursos_memoria(proceso);
    liberar_swap_proceso(proceso);
    remover_proceso_lista_global(pid);

    log_info(memoria_log, "Proceso %u finalizado y recursos liberados.", pid);
    return true;
}

t_tabla_pagina* crear_tabla_pagina_nivel(int nivel_actual, int niveles_totales) {
    // Usá la variable global ENTRADAS_POR_TABLA para saber cuántas entradas tiene cada nivel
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

