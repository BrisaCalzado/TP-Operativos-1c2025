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
    limpiar_swap(PATH_SWAPFILE, TAMANIO_SWAP);
    inicializar_bitmap_swap(N_SLOTS);
    pthread_mutex_init(&mutex_swapfile,NULL);
    abrir_swap(PATH_SWAPFILE);
    log_debug(memoria_log_debug,"si se pudo init swap");
}

void inicializar_bitmap_swap(int n_slots) {
    if (bitmap_swap_slots != NULL) {
        free(bitmap_swap_slots);
    }
    bitmap_swap_slots = calloc(n_slots, sizeof(bool));
    pthread_mutex_init(&mutex_bitmap_swap,NULL);
}
void limpiar_swap(const char* path_swap, size_t tamanio_swap) {
    FILE* f = fopen(path_swap, "wb");
    if (!f) {
        perror("Error limpiando swapfile");
        return;
    }
    // Crear un buffer de ceros (puede ser más chico, por ejemplo 1 MB e ir de a bloques)
    size_t block = 1024 * 1024;
    char* zeros = calloc(block, 1);
    size_t escritos = 0;
    while (escritos < tamanio_swap) {
        size_t to_write = block;
        if (tamanio_swap - escritos < block) to_write = tamanio_swap - escritos;
        fwrite(zeros, 1, to_write, f);
        escritos += to_write;
    }
    free(zeros);
    fclose(f);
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
// Función auxiliar para simular retardo de SWAP
void aplicar_retardo_swap() {
    if (RETARDO_SWAP > 0) {
        usleep(RETARDO_SWAP * 1000); // RETARDO_SWAP en milisegundos
    }
}
// swap_fd debe estar abierto y válido ANTES de llamar a esta función
bool escribir_pagina_swap(int swap_offset, void* page_data, size_t tamanio_pagina) {
    pthread_mutex_lock(&mutex_swapfile);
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
    aplicar_retardo_swap();
    pthread_mutex_unlock(&mutex_swapfile);
    return true;
}

int reservar_slot_swap(void) {
    pthread_mutex_lock(&mutex_bitmap_swap);
    for (int i = 0; i < N_SLOTS; i++) {
        if (!bitmap_swap_slots[i]) {
            bitmap_swap_slots[i] = true;
            return i;
        }
    }
    pthread_mutex_unlock(&mutex_bitmap_swap);
    return -1; // No hay slot libre
}

/*void liberar_slot_swap(int slot) {
    
    if (slot >= 0 && slot < N_SLOTS) {
        pthread_mutex_lock(&mutex_bitmap_swap);
        bitmap_swap_slots[slot] = false;
        pthread_mutex_unlock(&mutex_bitmap_swap);
}
}*/

void liberar_slot_swap(int slot) {
    if (slot >= 0 && slot < N_SLOTS) {
        pthread_mutex_lock(&mutex_bitmap_swap);
        bitmap_swap_slots[slot] = false;
        
        lseek(swap_fd, slot * TAM_PAGINA, SEEK_SET);
        char* buffer_cero = calloc(1, TAM_PAGINA);
        write(swap_fd, buffer_cero, TAM_PAGINA);
        free(buffer_cero);
        
        pthread_mutex_unlock(&mutex_bitmap_swap);
    }
}
        

int get_swap_slot_libre(void) {
    pthread_mutex_lock(&mutex_bitmap_swap);
    for (int i = 0; i < N_SLOTS; ++i) {
        if (!bitmap_swap_slots[i]) {
            pthread_mutex_unlock(&mutex_bitmap_swap);
            return i;
        }
    }
    pthread_mutex_unlock(&mutex_bitmap_swap);
    return -1;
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

    aplicar_retardo_swap(); // Simula el retardo SWAP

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
    pthread_mutex_lock(&memoria_global->mutex);
    for (int f = 0; f < memoria_global->frames_totales; f++) {
        if (!memoria_global->frames[f].ocupado) {
            frame = f;
            memoria_global->frames[f].ocupado = true;
            memoria_global->frames[f].pid = proceso->pid;
            memoria_global->frames[f].pagina = nro_pagina;
            break;
        }
    }
    pthread_mutex_unlock(&memoria_global->mutex);

    if (frame == -1) {
        log_error(memoria_log_debug, "No hay frames libres para traer página de swap (PID %u, Página %u)", proceso->pid, nro_pagina);
        return false;
    }

    // 2. Buscar la entrada en la tabla de páginas
    pthread_mutex_lock(&memoria_global->mutex_procesos);
    t_entrada_tabla_paginas* entrada = buscar_entrada_tabla_pagina(proceso->tabla_raiz, nro_pagina, CANTIDAD_NIVELES, ENTRADAS_POR_TABLA);
    pthread_mutex_unlock(&memoria_global->mutex_procesos);

    if (!entrada || entrada->swap_offset == -1) {
        log_error(memoria_log_debug, "No se puede traer página: entrada inválida o no está en swap (PID %u, Página %u)", proceso->pid, nro_pagina);
        // Liberar el frame que ya habíamos reservado
         pthread_mutex_lock(&memoria_global->mutex);
        memoria_global->frames[frame].ocupado = false;
        memoria_global->frames[frame].pid = 0;
        memoria_global->frames[frame].pagina = 0;
        pthread_mutex_unlock(&memoria_global->mutex);
        return false;
    }

    // 3. Leer la página desde swap al frame asignado
    void* destino = (uint8_t*)memoria_global->espacio_usuario + frame * TAM_PAGINA;
    bool ok = false;
    pthread_mutex_lock(&mutex_swapfile);
    ok = leer_pagina_swap(entrada->swap_offset, destino, TAM_PAGINA);
    pthread_mutex_unlock(&mutex_swapfile);


    if (!ok) {
        log_error(memoria_log_debug, "Error leyendo página de swap (PID %u, Página %u, offset %d)", proceso->pid, nro_pagina, entrada->swap_offset);
        pthread_mutex_lock(&memoria_global->mutex);
        memoria_global->frames[frame].ocupado = false;
        memoria_global->frames[frame].pid = 0;
        memoria_global->frames[frame].pagina = 0;
        pthread_mutex_unlock(&memoria_global->mutex);
        return false;
    }

    // 4. Actualizar la entrada de la tabla de páginas
    pthread_mutex_lock(&memoria_global->mutex_procesos);
    entrada->presente = true;
    entrada->frame = frame;
    entrada->modificada = false;
    pthread_mutex_unlock(&memoria_global->mutex_procesos);

    pthread_mutex_lock(&mutex_swapfile);
    bitmap_swap_slots[entrada->swap_offset] = false;
    entrada->swap_offset = -1;
    pthread_mutex_unlock(&mutex_swapfile);

    proceso->subidas_mem_prin++;
    log_debug(memoria_log_debug, "Swap-in: página %u de PID %u traída a frame %d", nro_pagina, proceso->pid, frame);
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

void limpiar_swapfile_selectivo(t_proceso_memoria* proceso) {
    pthread_mutex_lock(&mutex_swapfile);
    pthread_mutex_lock(&mutex_bitmap_swap);
    
    char* buffer_cero = calloc(1, TAM_PAGINA);
    uint32_t paginas_proceso = (proceso->tamanio + TAM_PAGINA - 1) / TAM_PAGINA;

    for (uint32_t pagina = 0; pagina < paginas_proceso; pagina++) {
        t_entrada_tabla_paginas* entrada = buscar_entrada_tabla_pagina(
            proceso->tabla_raiz, pagina, CANTIDAD_NIVELES, ENTRADAS_POR_TABLA);

        // Usar swap_offset_anterior para limpiar
        if (entrada && entrada->swap_offset_anterior != -1) {
            lseek(swap_fd, entrada->swap_offset_anterior * TAM_PAGINA, SEEK_SET);
            write(swap_fd, buffer_cero, TAM_PAGINA);

            // Liberar slot en bitmap (por si no lo hiciste antes)
            bitmap_swap_slots[entrada->swap_offset_anterior] = false;
            entrada->swap_offset_anterior = -1;

            log_debug(memoria_log_debug, "Limpieza swap: PID %u Pág %u Slot %d", 
                     proceso->pid, pagina, entrada->swap_offset_anterior);
        }
    }
    
    free(buffer_cero);
    pthread_mutex_unlock(&mutex_bitmap_swap);
    pthread_mutex_unlock(&mutex_swapfile);
}