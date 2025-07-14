#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "memoria-estructuras.h"

bool finalizar_proceso_en_memoria(uint32_t pid);
void liberar_tabla_pagina_nivel(t_tabla_pagina* tabla, int nivel_actual, int niveles_totales);
void liberar_frames_y_swap_callback(t_entrada_tabla_paginas* entrada, int nivel, int* indices, void* ctx);
void log_metricas_proceso(uint32_t pid);