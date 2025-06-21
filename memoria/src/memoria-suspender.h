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

// Utilidades para recorrer tablas de páginas
void recorrer_tabla_paginas_rec(
    t_tabla_pagina* tabla,
    int nivel_actual,
    int* indices,
    void (*accion)(t_entrada_tabla_paginas*, int, int*, void*),
    void* context
);

void recorrer_todas_las_paginas(
    t_tabla_pagina* tabla_raiz,
    void (*accion)(t_entrada_tabla_paginas*, int, int*, void*),
    void* context
);