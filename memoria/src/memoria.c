#include <memoria.h>


int main(int argc, char* argv[]) {
    
    memoria_log = iniciar_logger("memoria.log", "MEMORIA_LOG", 1, LOG_LEVEL_INFO);
   

    memoria_log_debug = iniciar_logger("memoria-debugging.log", "MEMORIA_LOG", 1, LOG_LEVEL_DEBUG);
   

    memoria_config = iniciar_config("/home/utnso/tp-2025-1c-The-SysOps-Team/memoria/memoria_config.config"); 

    PUERTO_ESCUCHA  = config_get_string_value(memoria_config, "PUERTO_ESCUCHA");
    TAM_MEMORIA = config_get_int_value(memoria_config, "TAM_MEMORIA");
    TAM_PAGINA = config_get_int_value(memoria_config, "TAM_PAGINA");
    ENTRADAS_POR_TABLA = config_get_int_value(memoria_config, "ENTRADAS_POR_TABLA");
    CANTIDAD_NIVELES = config_get_int_value(memoria_config, "CANTIDAD_NIVELES");
    RETARDO_MEMORIA = config_get_int_value(memoria_config, "RETARDO_MEMORIA");
    PATH_SWAPFILE = config_get_string_value(memoria_config, "PATH_SWAPFILE");
    RETARDO_SWAP = config_get_int_value(memoria_config, "RETARDO_SWAP");
    LOG_LEVEL = config_get_string_value(memoria_config, "LOG_LEVEL");           // no se si esta bien
    DUMP_PATH = config_get_string_value(memoria_config, "DUMP_PATH");
    PATH_INSTRUCCIONES = config_get_string_value(memoria_config, "PATH_INSTRUCCIONES");


 // Inicializar estructuras
    memoria_global = malloc(sizeof(t_memoria_system));
    memoria_global->espacio_usuario = malloc(TAM_MEMORIA);
    memoria_global->procesos = list_create();
    memoria_global->frames_totales = TAM_MEMORIA / TAM_PAGINA;
    memoria_global->frames_libres = memoria_global->frames_totales;
    pthread_mutex_init(&memoria_global->mutex, NULL);

    CANTIDAD_FRAMES = TAM_MEMORIA / TAM_PAGINA;
    bitmap_frames = calloc(CANTIDAD_FRAMES, sizeof(bool)); // todos en false al inicio
    //memoria_global = inicializar_memoria_system(conf);
    //Inicializar swap
////////

    //Iniciar servidor de memoria
    fd_memoria = iniciar_servidor(PUERTO_ESCUCHA, memoria_log, "Memoria Iniciada");

    while (1) {
        int fd_cliente = esperar_cliente(fd_memoria, memoria_log, "");
        if (fd_cliente < 0)
        continue;

        pthread_t hilo;
        int* fd_ptr = malloc(sizeof(int));
        *fd_ptr = fd_cliente;
        pthread_create(&hilo, NULL, (void*)atender_memoria_cliente, fd_ptr);
        pthread_detach(hilo);
    }

    return EXIT_SUCCESS;

 }











