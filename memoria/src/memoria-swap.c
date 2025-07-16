#include "memoria-swap.h"
#include <unistd.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/types.h>
#include <stdio.h>
#include <pthread.h>
#include "gestor-memoria.h"
#include <stdint.h>
#include "memoria-admin.h"

int swap_fd = -1;
int TAMANIO_SWAP = 0;
int N_SLOTS = 0;

//init
void inicializar_swap() {
    TAMANIO_SWAP = 2 * CANTIDAD_FRAMES * TAM_PAGINA;
    N_SLOTS = TAMANIO_SWAP / TAM_PAGINA;

    asegurar_tamanio_swap(PATH_SWAPFILE, TAMANIO_SWAP);

    inicializar_bitmap_swap(N_SLOTS);

    abrir_swap(PATH_SWAPFILE);
    log_debug(memoria_log_debug,"si se pudo init swap");
}

void inicializar_bitmap_swap(int n_slots) {
    if (bitmap_swap_slots != NULL) {
        free(bitmap_swap_slots);
    }
    bitmap_swap_slots = calloc(n_slots, sizeof(bool));
}

void asegurar_tamanio_swap(const char* path_swap, size_t tamanio_swap) {
    int fd = open(path_swap, O_RDWR | O_CREAT, 0664);
    if (fd == -1) {
        perror("Error abriendo archivo swap");
        return;
    }
    // Setea el tamaño del archivo swap
    if (ftruncate(fd, tamanio_swap) == -1) {
        perror("Error seteando tamaño de swapfile");
    }
    close(fd);
}

void liberar_bitmap_swap() {
    if (bitmap_swap_slots != NULL) {
        free(bitmap_swap_slots);
        bitmap_swap_slots = NULL;
    }
}
void cerrar_swap() {
    if (swap_fd != -1) {
        close(swap_fd);
        swap_fd = -1;
    }
}
// swap_fd debe estar abierto y válido ANTES de llamar a esta función
bool escribir_pagina_swap(int swap_offset, void* page_data, size_t tamanio_pagina) {
    // Desplazamos el puntero de archivo al offset correspondiente
    off_t pos = lseek(swap_fd, swap_offset * tamanio_pagina, SEEK_SET);
    if (pos == (off_t)-1) {
        perror("Error con lseek al escribir en SWAP");
        return false;
    }
    // Escribimos la página completa
    ssize_t escritos = write(swap_fd, page_data, tamanio_pagina);
    if (escritos != (ssize_t)tamanio_pagina) {
        perror("Error con write al escribir en SWAP");
        return false;
    }
    return true;
}

int reservar_slot_swap(void) {
    for (int i = 0; i < N_SLOTS; i++) {
        if (!bitmap_swap_slots[i]) {
            bitmap_swap_slots[i] = true;
            return i;
        }
    }
    return -1; // No hay slot libre
}

void liberar_slot_swap(int slot) {
    if (slot >= 0 && slot < N_SLOTS)
        bitmap_swap_slots[slot] = false;
}

int get_swap_slot_libre(void) {
    for (int i = 0; i < N_SLOTS; ++i) {
        if (!bitmap_swap_slots[i]) {
            return i;
        }
    }
    return -1;
}

static pthread_mutex_t mutex_swapfile = PTHREAD_MUTEX_INITIALIZER;

// Función auxiliar para simular retardo de SWAP
static void aplicar_retardo_swap() {
    if (RETARDO_SWAP > 0) {
        usleep(RETARDO_SWAP * 1000); // RETARDO_SWAP en milisegundos
    }
}


// Leer una página desde archivo SWAP
bool leer_pagina_swap(int swap_offset, void* buffer, size_t tamanio_pagina) {
    FILE* archivo_swap = NULL;

    pthread_mutex_lock(&mutex_swapfile);

    archivo_swap = fopen(PATH_SWAPFILE, "rb");
    if (archivo_swap == NULL) {
        log_error(memoria_log, "Error abriendo swapfile: %s", PATH_SWAPFILE);
        pthread_mutex_unlock(&mutex_swapfile);
        return false;
    }

    if (fseek(archivo_swap, swap_offset, SEEK_SET) != 0) {
        log_error(memoria_log, "Error en fseek al offset %d en swapfile", swap_offset);
        fclose(archivo_swap);
        pthread_mutex_unlock(&mutex_swapfile);
        return false;
    }

    size_t leidos = fread(buffer, 1, tamanio_pagina, archivo_swap);
    if (leidos != tamanio_pagina) {
        log_error(memoria_log, "Lectura incompleta de swapfile: esperados %zu bytes, leídos %zu", tamanio_pagina, leidos);
        fclose(archivo_swap);
        pthread_mutex_unlock(&mutex_swapfile);
        return false;
    }

    aplicar_retardo_swap(); // Simula el retardo SWAP si corresponde

    fclose(archivo_swap);
    pthread_mutex_unlock(&mutex_swapfile);

    log_info(memoria_log, "Lectura SWAP exitosa: offset %d, tamaño %zu bytes", swap_offset, tamanio_pagina);
    return true;
}

int abrir_swap(const char* path_swap) {
    // O_CREAT solo crea si no existe. 0664: permisos rw-rw-r--
    int fd = open(path_swap, O_RDWR | O_CREAT, 0664);
    if (fd == -1) {
        perror("Error abriendo archivo swap");
        return -1;
    }
    swap_fd = fd;
    return 0;
}

bool traer_pagina_de_swap(t_proceso_memoria* proceso, uint32_t nro_pagina) {
    // 1. Buscar frame libre
    int frame = -1;
    for (int f = 0; f < CANTIDAD_FRAMES; f++) {
        if (!bitmap_frames[f]) {
            frame = f;
            bitmap_frames[f] = true;
            break;
        }
    }
    if (frame == -1) {
        log_error(memoria_log, "No hay frames libres para traer página de swap (PID %u, Página %u)", proceso->pid, nro_pagina);
        return false;
    }

    // 2. Buscar la entrada en la tabla de páginas
    t_entrada_tabla_paginas* entrada = buscar_entrada_tabla_pagina(proceso->tabla_raiz, nro_pagina, CANTIDAD_NIVELES, ENTRADAS_POR_TABLA);
    if (!entrada || entrada->swap_offset == -1) {
        log_error(memoria_log, "No se puede traer página: entrada inválida o no está en swap (PID %u, Página %u)", proceso->pid, nro_pagina);
        // Liberar el frame que ya habíamos reservado
        bitmap_frames[frame] = false;
        return false;
    }

    // 3. Leer la página desde swap al frame asignado
    void* destino = (uint8_t*)memoria_global->espacio_usuario + frame * TAM_PAGINA;
    if (!leer_pagina_swap(entrada->swap_offset, destino, TAM_PAGINA)) {
        log_error(memoria_log, "Error leyendo página de swap (PID %u, Página %u, offset %d)", proceso->pid, nro_pagina, entrada->swap_offset);
        bitmap_frames[frame] = false;
        return false;
    }

    // 4. Actualizar la entrada de la tabla de páginas
    entrada->presente = true;
    entrada->frame = frame;
    entrada->modificada = false;
    bitmap_swap_slots[entrada->swap_offset] = false; // libera el slot de swap
    entrada->swap_offset = -1;

    proceso->subidas_mem_prin++;
    log_info(memoria_log, "Swap-in: página %u de PID %u traída a frame %d", nro_pagina, proceso->pid, frame);
    return true;
}

bool leer_pagina_entera(uint32_t pid, uint32_t nro_pagina, void* buffer) {
    t_proceso_memoria* proceso = buscar_proceso(pid);
    if (!proceso) {
        log_error(memoria_log, "[leer_pagina_entera] Proceso PID %u no encontrado", pid);
        return false;
    }

    uint32_t direccion_logica = nro_pagina * TAM_PAGINA;
    if (direccion_logica + TAM_PAGINA > proceso->tamanio) {
        log_error(memoria_log, "[leer_pagina_entera] PID:%u Página:%u fuera de rango (Tamaño:%u)", pid, nro_pagina, proceso->tamanio);
        return false;
    }

    t_entrada_tabla_paginas* entrada = buscar_entrada_tabla_pagina(proceso->tabla_raiz, nro_pagina, CANTIDAD_NIVELES, ENTRADAS_POR_TABLA);
    if (!entrada) {
        log_error(memoria_log, "[leer_pagina_entera] PID:%u Página:%u no existe", pid, nro_pagina);
        return false;
    }

    // Si la página no está presente, intentamos traerla de swap
    if (!entrada->presente || entrada->frame == -1) {
        log_info(memoria_log, "[leer_pagina_entera] PID:%u Página:%u está en SWAP, trayendo a RAM...", pid, nro_pagina);
        if (!traer_pagina_de_swap(proceso, nro_pagina)) {
            log_error(memoria_log, "[leer_pagina_entera] No se pudo traer la página %u de swap para PID %u", nro_pagina, pid);
            return false;
        }
        // Buscar de nuevo la entrada (pudo cambiar frame)
        entrada = buscar_entrada_tabla_pagina(proceso->tabla_raiz, nro_pagina, CANTIDAD_NIVELES, ENTRADAS_POR_TABLA);
    }

    uint32_t direccion_fisica = entrada->frame * TAM_PAGINA;
    if (direccion_fisica + TAM_PAGINA > (uint32_t)TAM_MEMORIA) {
        log_error(memoria_log, "[leer_pagina_entera] PID:%u Dirección física fuera de rango", pid);
        return false;
    }

    memcpy(buffer, (uint8_t*)memoria_global->espacio_usuario + direccion_fisica, TAM_PAGINA);
    proceso->lecturas_mem++;
    log_info(memoria_log, "## PID: %u - Lectura Página Completa (con swap-in si fue necesario) - Página: %u - Frame: %d", pid, nro_pagina, entrada->frame);
    return true;
}

bool escribir_pagina_entera(uint32_t pid, uint32_t nro_pagina, void* buffer) {
    t_proceso_memoria* proceso = buscar_proceso(pid);
    if (!proceso) {
        log_error(memoria_log, "[escribir_pagina_entera] Proceso PID %u no encontrado", pid);
        return false;
    }

    uint32_t direccion_logica = nro_pagina * TAM_PAGINA;
    if (direccion_logica + TAM_PAGINA > proceso->tamanio) {
        log_error(memoria_log, "[escribir_pagina_entera] PID:%u Página:%u fuera de rango (Tamaño:%u)", pid, nro_pagina, proceso->tamanio);
        return false;
    }

    t_entrada_tabla_paginas* entrada = buscar_entrada_tabla_pagina(proceso->tabla_raiz, nro_pagina, CANTIDAD_NIVELES, ENTRADAS_POR_TABLA);
    if (!entrada) {
        log_error(memoria_log, "[escribir_pagina_entera] PID:%u Página:%u no existe", pid, nro_pagina);
        return false;
    }

    // Si la página no está presente, intentamos traerla de swap
    if (!entrada->presente || entrada->frame == -1) {
        log_info(memoria_log, "[escribir_pagina_entera] PID:%u Página:%u está en SWAP, trayendo a RAM...", pid, nro_pagina);
        if (!traer_pagina_de_swap(proceso, nro_pagina)) {
            log_error(memoria_log, "[escribir_pagina_entera] No se pudo traer la página %u de swap para PID %u", nro_pagina, pid);
            return false;
        }
        entrada = buscar_entrada_tabla_pagina(proceso->tabla_raiz, nro_pagina, CANTIDAD_NIVELES, ENTRADAS_POR_TABLA);
    }

    uint32_t direccion_fisica = entrada->frame * TAM_PAGINA;
    if (direccion_fisica + TAM_PAGINA > (uint32_t)TAM_MEMORIA) {
        log_error(memoria_log, "[escribir_pagina_entera] PID:%u Dirección física fuera de rango", pid);
        return false;
    }

    memcpy((uint8_t*)memoria_global->espacio_usuario + direccion_fisica, buffer, TAM_PAGINA);
    entrada->modificada = true;
    proceso->escrituras_mem++;
    log_info(memoria_log, "## PID: %u - Escritura Página Completa (con swap-in si fue necesario) - Página: %u - Frame: %d", pid, nro_pagina, entrada->frame);
    return true;
}