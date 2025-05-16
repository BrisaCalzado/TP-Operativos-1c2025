#include <cpu.h>


int main(int argc, char* argv[]){
    
    if (argc < 2){
    printf("Introducir identificador de la interfaz CPU. Uso: ./bin/io [identificador]\n");
    exit(EXIT_FAILURE);
    }
    
    identificador_cpu = atoi(argv[1]);

    cpu_log = iniciar_logger("cpu.log", "CPU_LOG", 1, LOG_LEVEL_INFO);

    cpu_log_debug = iniciar_logger("cpu-debugging.log", "CPU_LOG", 0, LOG_LEVEL_DEBUG);

    cpu_config = iniciar_config("/home/utnso/tp-2025-1c-The-SysOps-Team/cpu/cpu_config.config"); 
    
    IP_MEMORIA = config_get_string_value(cpu_config, "IP_MEMORIA");
    PUERTO_MEMORIA = config_get_string_value(cpu_config, "PUERTO_MEMORIA");
    IP_KERNEL = config_get_string_value(cpu_config, "IP_KERNEL");
    PUERTO_KERNEL_DISPATCH = config_get_string_value(cpu_config, "PUERTO_KERNEL_DISPATCH");
    PUERTO_KERNEL_INTERRUPT = config_get_string_value(cpu_config, "PUERTO_KERNEL_INTERRUPT");
    ENTRADAS_TLB = config_get_int_value(cpu_config, "ENTRADAS_TLB");
    REEMPLAZO_TLB = config_get_string_value(cpu_config, "REEMPLAZO_CACHE");
    ENTRADAS_CACHE = config_get_int_value(cpu_config, "ENTRADAS_CACHE");
    REEMPLAZO_CACHE = config_get_string_value(cpu_config, "REEMPLAZO_CACHE");
    RETARDO_CACHE = config_get_int_value(cpu_config, "RETARDO_CACHE");
    LOG_LEVEL = config_get_string_value(cpu_config, "LOG_LEVEL");


    //Conectarse con memoria
    fd_memoria = crear_conexion(IP_MEMORIA, PUERTO_MEMORIA);
    log_info(cpu_log, "Conexión a Memoria exitosa");


    //Conectarse con kernel
    fd_kernel_dispatch = crear_conexion(IP_KERNEL, PUERTO_KERNEL_DISPATCH);
    log_info(cpu_log, "Conexión a Kernel Dispatch exitosa");

    fd_kernel_interrupt = crear_conexion(IP_KERNEL, PUERTO_KERNEL_INTERRUPT);
    log_info(cpu_log, "Conexión a Kernel Interrupt exitosa");



    // Atender los mensajes de Kernel - Dispatch
    pthread_t hilo_kernel_dispatch;
    pthread_create(&hilo_kernel_dispatch, NULL, (void*)atender_cpu_kernel_dispatch, NULL);
    pthread_join(hilo_kernel_dispatch, NULL);

    // Atender los mensajes de Kernel - Interrupt
    pthread_t hilo_kernel_interrupt;
    pthread_create(&hilo_kernel_interrupt, NULL, (void*)atender_cpu_kernel_interrupt, NULL);
    pthread_join(hilo_kernel_interrupt, NULL);

    // Atender los mensajes de Kernel - Dispatch
    pthread_t hilo_memoria;
    pthread_create(&hilo_memoria, NULL, (void*)atender_cpu_memoria, NULL);
    pthread_join(hilo_memoria, NULL);
}




