#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include "memoria-swap.h"
#include <stdlib.h>

/*// Leer una página desde archivo SWAP
bool leer_pagina_swap(int swap_offset, void* buffer, size_t tamanio_pagina) {
    // 1. Abrir swapfile en modo rb
    // 2. Seek al offset correcto
    // 3. fread en buffer
    // 4. fclose, retornar éxito
}*/

extern int swap_fd; // file descriptor global del swap abierto en modo lectura/escritura

void escribir_pagina_swap(int swap_offset, void* origen, size_t tamanio) {
    off_t pos = lseek(swap_fd, swap_offset, SEEK_SET);
    if (pos == (off_t)-1) {
        // Manejar error
        return;
    }
    ssize_t escritos = write(swap_fd, origen, tamanio);
    if (escritos != tamanio) {
        // Manejar error
    }
}

bool* bitmap_swap_slots = NULL;
int N_SLOTS = 0;

void inicializar_bitmap_swap(int n_slots) {
    N_SLOTS = n_slots;
    bitmap_swap_slots = calloc(N_SLOTS, sizeof(bool));
}

int reservar_slot_swap() {
    for (int i = 0; i < N_SLOTS; i++) {
        if (!bitmap_swap_slots[i]) {
            bitmap_swap_slots[i] = true;
            return i;
        }
    }
    return -1;
}

void liberar_slot_swap(int slot) {
    if (slot >= 0 && slot < N_SLOTS)
        bitmap_swap_slots[slot] = false;
}