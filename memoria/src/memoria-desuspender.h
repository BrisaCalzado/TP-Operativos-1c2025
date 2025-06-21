#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "memoria-estructuras.h"

// Funciones de desuspensión de procesos
bool desuspender_proceso(uint32_t pid);

// Utilidades para manejo de tablas (si son necesarias al desuspender)
void obtener_indices_niveles(
    uint32_t pagina,
    int* indices,
    int niveles,
    int entradas_por_tabla
);

t_entrada_tabla_paginas* buscar_entrada_tabla_pagina(
    t_tabla_pagina* raiz,
    uint32_t pagina,
    int niveles,
    int entradas_por_tabla
);