#ifndef MEMORIA_SWAP_H_
#define MEMORIA_SWAP_H_

#include <stdbool.h>
#include <stddef.h>
#include "memoria-desuspender.h"
#include "memoria-suspender.h"

// Descriptor global del archivo swap
extern int swap_fd;

// Bitmap de slots: true=ocupado, false=libre
extern bool* bitmap_swap_slots;

// Cantidad de slots disponibles en swap
extern int N_SLOTS;

void inicializar_swap(); //si

// Inicializa el bitmap de slots para swap
void inicializar_bitmap_swap(int n_slots); //si

void asegurar_tamanio_swap(const char* path_swap, size_t tamanio_swap); //si
void limpiar_swap(const char* path_swap, size_t tamanio_swap);

void liberar_bitmap_swap(); //si

void cerrar_swap(); //si

void aplicar_retardo_swap();

// Escribe una página en el swap en el offset correspondiente al slot
bool escribir_pagina_swap(int swap_offset, void* page_data, size_t tamanio_pagina);

// Reserva un slot libre en el swap (lo marca ocupado y lo devuelve), o -1 si no hay
int reservar_slot_swap(void);

// Libera un slot (lo marca como libre)
void liberar_slot_swap(int slot);
void limpiar_swapfile_selectivo(t_proceso_memoria* proceso);


// Devuelve el índice del primer slot libre, o -1 si no hay slots libres
int get_swap_slot_libre(void);

int abrir_swap(const char* path_swap);

bool leer_pagina_swap(int swap_offset, void* buffer, size_t tamanio_pagina);

bool traer_pagina_de_swap(t_proceso_memoria* proceso, uint32_t nro_pagina);

bool escribir_pagina_entera(uint32_t pid, uint32_t nro_pagina, void* buffer);

bool leer_pagina_entera(uint32_t pid, uint32_t nro_pagina, void* buffer);


#endif // MEMORIA_SWAP_H_