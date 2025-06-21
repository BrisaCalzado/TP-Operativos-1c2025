#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "memoria-estructuras.h"

// Inicialización y manejo de slots de swap
void inicializar_bitmap_swap(int n_slots);
int reservar_slot_swap(void);
void liberar_slot_swap(int slot);
void escribir_pagina_swap(int swap_offset, void* origen, size_t tamanio);
int get_swap_slot_libre(void);

// Variables globales relacionadas al swap
extern bool* bitmap_swap_slots;
extern int N_SLOTS;
extern int swap_fd;

// Funciones de manejo de procesos en swap
t_proceso_memoria* buscar_proceso_suspendido(uint32_t pid);
bool cargar_proceso_de_swap(t_proceso_memoria* proceso);
void mover_a_memoria_principal(t_proceso_memoria* proceso);