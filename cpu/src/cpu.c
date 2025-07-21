#include <cpu.h>

int main(int argc, char* argv[]){
    
    if (argc < 2){
    printf("Introducir identificador de la interfaz CPU. Uso: ./bin/cpu [identificador]\n");
    exit(EXIT_FAILURE);
    }
    
    identificador_cpu = atoi(argv[1]);

    //Archivo .log distinto para cada CPU 
    char log_file[50];
    sprintf(log_file, "logs/cpu%d.log", identificador_cpu); 
    cpu_log = iniciar_logger(log_file, "CPU", true, LOG_LEVEL_INFO);

    char debug_file[50];
    sprintf(debug_file, "logs/cpu%d-debug.log", identificador_cpu);
    cpu_log_debug = iniciar_logger(debug_file, "CPU_DEBUG", true, LOG_LEVEL_DEBUG);

    log_debug(cpu_log_debug, "CPU %d iniciada", identificador_cpu);

    char ruta_config[100];
    sprintf(ruta_config, "configs/cpu%d.config", identificador_cpu);
    cpu_config = iniciar_config(ruta_config);
    
    IP_MEMORIA = config_get_string_value(cpu_config, "IP_MEMORIA");
    PUERTO_MEMORIA = config_get_string_value(cpu_config, "PUERTO_MEMORIA");
    IP_KERNEL = config_get_string_value(cpu_config, "IP_KERNEL");
    PUERTO_KERNEL_DISPATCH = config_get_string_value(cpu_config, "PUERTO_KERNEL_DISPATCH");
    PUERTO_KERNEL_INTERRUPT = config_get_string_value(cpu_config, "PUERTO_KERNEL_INTERRUPT");
    ENTRADAS_TLB = config_get_int_value(cpu_config, "ENTRADAS_TLB");
    REEMPLAZO_TLB = config_get_string_value(cpu_config, "REEMPLAZO_TLB");
    ENTRADAS_CACHE = config_get_int_value(cpu_config, "ENTRADAS_CACHE");
    REEMPLAZO_CACHE = config_get_string_value(cpu_config, "REEMPLAZO_CACHE");
    RETARDO_CACHE = config_get_int_value(cpu_config, "RETARDO_CACHE");
    LOG_LEVEL = config_get_string_value(cpu_config, "LOG_LEVEL");

    //Inicializacion de TLB
    tlb_init(ENTRADAS_TLB, REEMPLAZO_TLB);
    
    //Inicializacion de CACHE
    cache_init(ENTRADAS_CACHE, REEMPLAZO_CACHE);

    //Inicializar semaforos
    sem_init(&sem_ciclo_instruccion, 0, 0); 

    //Inicializar contexto
    contexto_actual.pid = 0;
    contexto_actual.pc = 0;
    contexto_actual.ejecutando = false;
    pthread_mutex_init(&contexto_actual.mutex, NULL);
    pthread_mutex_init(&mutex_interrupcion, NULL);
    interrupcion_recibida = false;

    //Conectarse con memoria
    fd_memoria = crear_conexion(IP_MEMORIA, PUERTO_MEMORIA);
    log_debug(cpu_log_debug, "Conexión a Memoria exitosa");
    log_debug(cpu_log_debug, "FD conectado a Memoria: %d", fd_memoria);
    enviar_handshake_cpu(fd_memoria, identificador_cpu);
    log_debug(cpu_log_debug, "CPU %d: Handshake enviado a Memoria", identificador_cpu);
    

    //Conectarse con kernel
    fd_kernel_dispatch = crear_conexion(IP_KERNEL, PUERTO_KERNEL_DISPATCH);

    fd_kernel_interrupt = crear_conexion(IP_KERNEL, PUERTO_KERNEL_INTERRUPT);
    log_debug(cpu_log_debug, "Conexión a Kernel Interrupt exitosa");

    enviar_handshake_cpu(fd_kernel_dispatch, identificador_cpu);
    enviar_handshake_cpu(fd_kernel_interrupt, identificador_cpu);
    log_debug(cpu_log_debug, "CPU %d: Handshake enviado al Kernel", identificador_cpu);

    //Obtener configuracion de paginacion
    obtener_config_paginacion_memoria();

    // Atender los mensajes
    pthread_t hilo_kernel_dispatch, hilo_kernel_interrupt,hilo_ciclo; 
   
    pthread_create(&hilo_ciclo, NULL, (void*)ciclo_de_instruccion, NULL);
    pthread_create(&hilo_kernel_dispatch, NULL, (void*)atender_cpu_kernel_dispatch, NULL);
    pthread_create(&hilo_kernel_interrupt, NULL, (void*)atender_cpu_kernel_interrupt, NULL); 
    

    //Esperar a que terminen
    pthread_join(hilo_ciclo, NULL);
    pthread_join(hilo_kernel_dispatch, NULL);
    pthread_join(hilo_kernel_interrupt, NULL); 

    // Liberar recursos 
    
    tlb_destroy();
    cache_destroy();

    // Cerrar conexiones
    close(fd_memoria);
    close(fd_kernel_dispatch);
    close(fd_kernel_interrupt);

    // Liberar config
    config_destroy(cpu_config);

    // Liberar logs
    log_destroy(cpu_log);
    if (cpu_log_debug != NULL) log_destroy(cpu_log_debug);

    // Liberar cola de instrucciones si la usas
    if (cola_instrucciones != NULL) squeue_destroy(cola_instrucciones);

    // Destruir mutex
    pthread_mutex_destroy(&contexto_actual.mutex);
    pthread_mutex_destroy(&mutex_interrupcion);
    

    return EXIT_SUCCESS;
}


