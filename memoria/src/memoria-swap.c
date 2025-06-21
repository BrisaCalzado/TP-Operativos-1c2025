#include "memoria-swap.h"
#include <unistd.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/types.h>
#include <stdio.h>

int swap_fd = -1;
bool* bitmap_swap_slots = NULL;
int N_SLOTS = 0;

void inicializar_bitmap_swap(int n_slots) {
    N_SLOTS = n_slots;
    if (bitmap_swap_slots != NULL) {
        free(bitmap_swap_slots);
    }
    bitmap_swap_slots = calloc(N_SLOTS, sizeof(bool));
}

bool escribir_pagina_swap(int swap_offset, void* page_data, size_t tamanio_pagina) {
    off_t pos = lseek(swap_fd, swap_offset * tamanio_pagina, SEEK_SET);
    if (pos == (off_t)-1) {
        // Manejar error de posicionamiento
        return false;
    }
    ssize_t escritos = write(swap_fd, page_data, tamanio_pagina);
    if (escritos != (ssize_t)tamanio_pagina) {
        // Manejar error de escritura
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

// Leer una página desde archivo SWAP
bool leer_pagina_swap(int swap_offset, void* buffer, size_t tamanio_pagina) {
    off_t pos = lseek(swap_fd, swap_offset, SEEK_SET);
    if (pos == (off_t)-1) {
        // Error al posicionar el puntero
        return false;
    }
    ssize_t leidos = read(swap_fd, buffer, tamanio_pagina);
    if (leidos != (ssize_t)tamanio_pagina) {
        // Error o lectura incompleta
        return false;
    }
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