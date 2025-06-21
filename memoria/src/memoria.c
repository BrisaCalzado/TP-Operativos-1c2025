#include "memoria.h"

// Definiciones REALES de variables globales:
t_log* memoria_log = NULL;
t_log* memoria_log_debug = NULL;
t_config* memoria_config = NULL;

int fd_memoria = 0;
int fd_cpu = 0;
int fd_kernel = 0;
char* PUERTO_ESCUCHA = NULL;
int TAM_MEMORIA = 0;
int TAM_PAGINA = 0;
int ENTRADAS_POR_TABLA = 0;
int CANTIDAD_NIVELES = 0;
int RETARDO_MEMORIA = 0;
char* PATH_SWAPFILE = NULL;
int RETARDO_SWAP = 0;
char* LOG_LEVEL = NULL;
char* DUMP_PATH = NULL;
char* PATH_INSTRUCCIONES = NULL;

t_list* lista_global_procesos = NULL;
t_memoria_system* memoria_global = NULL;
uint32_t CANTIDAD_FRAMES = 0;
bool* bitmap_frames = NULL;
bool* bitmap_swap = NULL;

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
    LOG_LEVEL = config_get_string_value(memoria_config, "LOG_LEVEL");
    DUMP_PATH = config_get_string_value(memoria_config, "DUMP_PATH");
    PATH_INSTRUCCIONES = config_get_string_value(memoria_config, "PATH_INSTRUCCIONES");

    // Inicializar estructuras
    memoria_global = malloc(sizeof(t_memoria_system));
    memoria_global->espacio_usuario = malloc(TAM_MEMORIA);
    memoria_global->procesos = list_create();
    memoria_global->frames_totales = TAM_MEMORIA / TAM_PAGINA;
    memoria_global->frames_libres = memoria_global->frames_totales;
    pthread_mutex_init(&memoria_global->mutex, NULL);

    lista_global_procesos = list_create();

    CANTIDAD_FRAMES = TAM_MEMORIA / TAM_PAGINA;
    bitmap_frames = calloc(CANTIDAD_FRAMES, sizeof(bool)); // todos en false al inicio

    // ----- INICIALIZACIÓN DE SWAP -----
    int TAMANIO_SWAP = config_get_int_value(memoria_config, "TAMANIO_SWAP"); // Agrega esto a tu config
    int CANTIDAD_SLOTS_SWAP = TAMANIO_SWAP / TAM_PAGINA;
    bitmap_swap = calloc(CANTIDAD_SLOTS_SWAP, sizeof(bool)); // todos en false al inicio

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










