#ifndef CPU_MMU_H_
#define CPU_MMU_H_

#include <gestor-cpu.h>

typedef struct {
    uint32_t tam_pagina;
    uint32_t niveles;
    uint32_t entradas_por_tabla;
} t_config_paginacion;

t_config_paginacion config_paginacion;

void obtener_config_paginacion_memoria();
uint32_t traducir_direccion(uint32_t dir_logica, uint32_t pid);

#endif
