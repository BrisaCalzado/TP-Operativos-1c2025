#ifndef CPU_MMU_H_
#define CPU_MMU_H_

#include <gestor-cpu.h>

//No pongo la estructura acá porque genera problemas con las dependencias
//Se hacen multiples declaraciones y rompe todo

void obtener_config_paginacion_memoria();
uint32_t traducir_direccion(uint32_t dir_logica, uint32_t pid);

#endif
