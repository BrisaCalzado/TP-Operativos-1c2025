
#ifndef CONFIG_H
#define CONFIG_H

typedef struct {
    int tam_memoria;// falta log level y puerto escucha
    int tam_pagina;
    int entradas_por_tabla;
    int cantidad_niveles;
    int retardo_memoria;
    int retardo_swap;
    char* path_swapfile;
    char* path_instrucciones;
    char* dump_path;
} t_config_memoria;

t_config_memoria* cargar_configuracion(const char* path);
void destruir_configuracion(t_config_memoria* config);

#endif
