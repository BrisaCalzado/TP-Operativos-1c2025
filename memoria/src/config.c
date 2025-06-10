/*
#include "config.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

t_config_memoria* cargar_configuracion(const char* path) {
    FILE* archivo = fopen(path, "r");
    if (!archivo) return NULL;

    t_config_memoria* config = malloc(sizeof(t_config_memoria));
    config->path_swapfile = malloc(256);
    config->path_instrucciones = malloc(256);
    config->dump_path = malloc(256);

    char clave[128], valor[256];
// el programa está leyendo líneas de un archivo con formato tipo clave=valor, 
// y lo hace en un bucle que continúa hasta el fin del archivo (EOF).
    while (fscanf(archivo, "%[^=]=%s\n", clave, valor) != EOF) {
        if (strcmp(clave, "TAM_MEMORIA") == 0)
            config->tam_memoria = atoi(valor);
        else if (strcmp(clave, "TAM_PAGINA") == 0)
            config->tam_pagina = atoi(valor);
        else if (strcmp(clave, "ENTRADAS_POR_TABLA") == 0)
            config->entradas_por_tabla = atoi(valor);
        else if (strcmp(clave, "CANTIDAD_NIVELES") == 0)
            config->cantidad_niveles = atoi(valor);
        else if (strcmp(clave, "RETARDO_MEMORIA") == 0)
            config->retardo_memoria = atoi(valor);
        else if (strcmp(clave, "RETARDO_SWAP") == 0)
            config->retardo_swap = atoi(valor);
        else if (strcmp(clave, "PATH_SWAPFILE") == 0)
            strcpy(config->path_swapfile, valor);
        else if (strcmp(clave, "DUMP_PATH") == 0)
            strcpy(config->dump_path, valor);
        else if (strcmp(clave, "PATH_INSTRUCCIONES") == 0)
            strcpy(config->path_instrucciones, valor);
    }

    fclose(archivo);
    return config;
} 

void destruir_configuracion(t_config_memoria* config) {
    free(config->path_swapfile);
    free(config->path_instrucciones);
    free(config->dump_path);
    free(config);
}    */

#include "config.h"
#include <stdio.h>

#include <commons/config.h>
#include <stdlib.h>
#include <string.h>

/*t_config_memoria* leer_configuracion(const char* path) {
   // t_config* config = config_create(path); 
    const char* path = "config/memoria.config";
    t_config* config = config_create((char*) path);*/
 t_config_memoria* leer_configuracion(const char* path) {
    t_config* config = config_create((char*) path);  // Cast porque config_create no tiene const

    if (!config) {
        perror("No se pudo abrir el archivo de configuración");
        exit(EXIT_FAILURE);
    }

    t_config_memoria* conf = malloc(sizeof(t_config_memoria));
    //conf->puerto_escucha = config_get_int_value(config, "PUERTO_ESCUCHA");
    conf->tam_memoria = config_get_int_value(config, "TAM_MEMORIA");
    conf->tam_pagina = config_get_int_value(config, "TAM_PAGINA");
    conf->entradas_por_tabla = config_get_int_value(config, "ENTRADAS_POR_TABLA");
    conf->cantidad_niveles = config_get_int_value(config, "CANTIDAD_NIVELES");
    conf->retardo_memoria = config_get_int_value(config, "RETARDO_MEMORIA");
    conf->retardo_swap = config_get_int_value(config, "RETARDO_SWAP");
    conf->path_swapfile = strdup(config_get_string_value(config, "PATH_SWAPFILE"));
    conf->dump_path = strdup(config_get_string_value(config, "DUMP_PATH"));
    conf->path_instrucciones = strdup(config_get_string_value(config, "PATH_INSTRUCCIONES"));
    //conf->log_level = strdup(config_get_string_value(config, "LOG_LEVEL"));

    config_destroy(config);
    return conf;
}
