#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "memoria-estructuras.h"

// Funciones de suspensión de procesos
bool suspender_proceso(uint32_t pid);

// Callback para suspender páginas presentes (usado en recorridos genéricos)
void suspender_pagina_si_presente(
    t_entrada_tabla_paginas* entrada,
    int nivel,
    int* indices,
    void* context
);
