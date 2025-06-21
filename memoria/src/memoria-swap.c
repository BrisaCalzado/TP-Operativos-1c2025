#include "memoria-swap.h"
#include <unistd.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/types.h>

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

void escribir_pagina_swap(int swap_offset, void* origen, size_t tamanio) {
    off_t pos = lseek(swap_fd, swap_offset, SEEK_SET);
    if (pos == (off_t)-1) {
        // Manejar error de posicionamiento
        return;
    }
    ssize_t escritos = write(swap_fd, origen, tamanio);
    if (escritos != (ssize_t)tamanio) {
        // Manejar error de escritura
    }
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