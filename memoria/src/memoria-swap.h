#ifndef MEMORIA_SWAP_H_
#define MEMORIA_SWAP_H_

#include <stdbool.h>
#include <stddef.h>

// Descriptor global del archivo swap
extern int swap_fd;

// Bitmap de slots: true=ocupado, false=libre
extern bool* bitmap_swap_slots;

// Cantidad de slots disponibles en swap
extern int N_SLOTS;

// Inicializa el bitmap de slots para swap
void inicializar_bitmap_swap(int n_slots);

// Escribe una página en el swap en el offset correspondiente al slot
bool escribir_pagina_swap(int swap_offset, void* page_data, size_t tamanio_pagina);

// Reserva un slot libre en el swap (lo marca ocupado y lo devuelve), o -1 si no hay
int reservar_slot_swap(void);

// Libera un slot (lo marca como libre)
void liberar_slot_swap(int slot);

// Devuelve el índice del primer slot libre, o -1 si no hay slots libres
int get_swap_slot_libre(void);

int abrir_swap(const char* path_swap);

#endif // MEMORIA_SWAP_H_