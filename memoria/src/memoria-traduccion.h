#ifndef TRADUCCION_H_
#define TRADUCCION_H_

#include "memoria-estructuras.h"
#include <stdint.h>

// Crea una estructura t_direccion_logica para N niveles (malloc).
t_direccion_logica* crear_direccion_logica();

// Libera la estructura t_direccion_logica y su array interno.
void destruir_direccion_logica(t_direccion_logica* dir);

// Descompone una dirección lógica uint32_t en array de entradas y offset.
void descomponer_direccion_logica(uint32_t dir_logica, t_direccion_logica* dir_out);

// Devuelve puntero a la entrada de página del último nivel, o NULL si error.
t_entrada_tabla_paginas* buscar_entrada_tabla_paginas_multinivel(t_tabla_pagina* tabla, t_direccion_logica* dir_log);

// Traduce dirección lógica descompuesta y retorna dirección física, o -1 si error.
int traducir_direccion_logica(t_tabla_pagina* tabla_raiz, t_direccion_logica* dir_log);

#endif /* TRADUCCION_H_ */