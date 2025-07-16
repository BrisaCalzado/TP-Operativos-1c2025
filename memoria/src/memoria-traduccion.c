#include "memoria-estructuras.h"
#include "gestor-memoria.h"
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>

extern int TAM_PAGINA;
extern int ENTRADAS_POR_TABLA;
extern int CANTIDAD_NIVELES;
extern t_log* memoria_log;

/**
 * Helper: Crea una estructura t_direccion_logica con memoria allocada para entradas.
 * El caller debe liberar con destruir_direccion_logica().
 */
t_direccion_logica* crear_direccion_logica() {
    t_direccion_logica* dir = malloc(sizeof(t_direccion_logica));
    dir->entradas = malloc(sizeof(uint32_t) * CANTIDAD_NIVELES);
    dir->offset = 0;
    return dir;
}

/**
 * Helper: Libera la memoria de una t_direccion_logica creada con crear_direccion_logica().
 */
void destruir_direccion_logica(t_direccion_logica* dir) {
    if (!dir) return;
    if (dir->entradas) free(dir->entradas);
    free(dir);
}

/**
 * Helper: Descompone una dirección lógica (uint32_t) en índices por nivel y offset, llenando dir_out.
 * 
 * Fórmulas:
 *   nro_pagina = dir_logica / TAM_PAGINA
 *   entrada_nivel_X = floor(nro_pagina / ENTRADAS_POR_TABLA^(N-X)) % ENTRADAS_POR_TABLA
 *   offset = dir_logica % TAM_PAGINA
 */
void descomponer_direccion_logica(uint32_t dir_logica, t_direccion_logica* dir_out) {
    uint32_t nro_pagina = dir_logica / TAM_PAGINA;
    dir_out->offset = dir_logica % TAM_PAGINA;

    for (int nivel = 0; nivel < CANTIDAD_NIVELES; nivel++) {
        uint32_t exponente = 1;
        for (int i = 0; i < CANTIDAD_NIVELES - (nivel + 1); i++)
            exponente *= ENTRADAS_POR_TABLA;
        dir_out->entradas[nivel] = (nro_pagina / exponente) % ENTRADAS_POR_TABLA;
    }
}

/**
 * Auxiliar: Navega la tabla multinivel y devuelve la entrada del último nivel.
 * Devuelve NULL si la página no está asignada en algún nivel.
 */
t_entrada_tabla_paginas* buscar_entrada_tabla_paginas_multinivel(t_tabla_pagina* tabla, t_direccion_logica* dir_log) {
    t_tabla_pagina* actual = tabla;
    for (int nivel = 0; nivel < CANTIDAD_NIVELES - 1; nivel++) {
        uint32_t idx = dir_log->entradas[nivel];
        if (!actual || idx >= ENTRADAS_POR_TABLA || !actual->entradas[idx].subtabla)
        return NULL;
        actual = actual->entradas[idx].subtabla;
    }
    uint32_t ultimo_idx = dir_log->entradas[CANTIDAD_NIVELES - 1];
    if (!actual || ultimo_idx >= ENTRADAS_POR_TABLA) return NULL;

    return &actual->entradas[ultimo_idx];
        
}

/**
 * Traduce una dirección lógica ya descompuesta a dirección física.
 * Retorna la dirección física o -1 en caso de error (página no presente).
 */
int traducir_direccion_logica(t_tabla_pagina* tabla_raiz, t_direccion_logica* dir_log) {
    t_entrada_tabla_paginas* entrada = buscar_entrada_tabla_paginas_multinivel(tabla_raiz, dir_log);
    if (!entrada) {
        log_error(memoria_log, "Fallo de traducción: entrada de tabla inválida");
        return -1;
    }
    if (!entrada->presente || entrada->frame < 0) {
        log_error(memoria_log, "Fallo de traducción: página no presente en memoria (swap o no asignada)");
        return -1;
    }
    int direccion_fisica = entrada->frame * TAM_PAGINA + dir_log->offset;
    log_info(memoria_log, "Traducción: frame %d, offset %u => dir física %d", entrada->frame, dir_log->offset, direccion_fisica);
    return direccion_fisica;
}
