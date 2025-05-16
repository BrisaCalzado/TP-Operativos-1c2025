#include <memoria.h>


int main(int argc, char* argv[]) {
    
    memoria_log = iniciar_logger("memoria.log", "MEMORIA_LOG", 1, LOG_LEVEL_INFO);
   

    memoria_log_debug = iniciar_logger("memoria-debugging.log", "MEMORIA_LOG", 0, LOG_LEVEL_DEBUG);
   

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

    log_info(memoria_log, "El valor de PUERTO_ESCUCHA es: %s", PUERTO_ESCUCHA);


    //Iniciar servidor de memoria
    fd_memoria = iniciar_servidor(PUERTO_ESCUCHA, memoria_log, "Memoria Iniciada");

    //Esperar conexion de Cpu
    log_info(memoria_log, "Esperando a la CPU");
    fd_cpu = esperar_cliente(fd_memoria, memoria_log, "CPU");

    //Esperar conexion de Kernel   ---> NO SE SI ESTA BIEN QUE ESTE
    log_info(memoria_log, "Esperando a Kernel");
    fd_kernel = esperar_cliente(fd_memoria, memoria_log, "KERNEL");

    //Atender los mensajes de CPU 
    pthread_t hilo_cpu;
    pthread_create(&hilo_cpu, NULL, (void*)atender_memoria_cpu, NULL);
    pthread_join(hilo_cpu, NULL);

    //Atender los mensajes de CPU - Interrupt
    pthread_t hilo_kernel;
    pthread_create(&hilo_kernel, NULL, (void*)atender_memoria_kernel, NULL);
    pthread_join(hilo_cpu, NULL);

 }







