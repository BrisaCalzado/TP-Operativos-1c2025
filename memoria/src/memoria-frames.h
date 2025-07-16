#pragma once
#include "memoria-estructuras.h"
#include "memoria.h"

void inicializar_tabla_frames(t_memoria_system* memoria_global);
int asignar_frame_libre(uint32_t pid, uint32_t pagina);
void inicializar_frame(int frame);