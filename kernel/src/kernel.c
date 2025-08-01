#include <kernel.h>

int main(int argc, char* argv[]) {

    if (argc < 3) {
    fprintf(stderr, "Uso: %s [archivo_pseudocodigo] [tamanio_proceso]\n", argv[0]);
    return EXIT_FAILURE;
    }

    archivo_pseudocodigo = argv[1];
    tamanio_proceso = atoi(argv[2]);
    
    //IGNORAR
    pthread_mutex_t mutex_dispositivos_io;

    //Configuración
    char* ruta_config = argv[3];
    kernel_config = iniciar_config(ruta_config); 
    
    //Logs
    kernel_log = iniciar_logger("kernel.log", "KERNEL_LOG", 1, LOG_LEVEL_INFO);
    kernel_log_debug = iniciar_logger("kernel-debugging.log", "KERNEL_LOG", 1, LOG_LEVEL_DEBUG);

    //Valores de configuración
    IP_MEMORIA = config_get_string_value(kernel_config, "IP_MEMORIA");
    PUERTO_MEMORIA = config_get_string_value(kernel_config, "PUERTO_MEMORIA");
    PUERTO_ESCUCHA_DISPATCH = config_get_string_value(kernel_config, "PUERTO_ESCUCHA_DISPATCH");
    PUERTO_ESCUCHA_INTERRUPT = config_get_string_value(kernel_config, "PUERTO_ESCUCHA_INTERRUPT");
    PUERTO_ESCUCHA_IO = config_get_string_value(kernel_config, "PUERTO_ESCUCHA_IO");
    ALGORITMO_CORTO_PLAZO = config_get_string_value(kernel_config, "ALGORITMO_CORTO_PLAZO");
    ALGORITMO_INGRESO_A_READY = config_get_string_value(kernel_config, "ALGORITMO_INGRESO_A_READY");
    LOG_LEVEL = config_get_string_value(kernel_config, "LOG_LEVEL");             // CREO QUE ESTA MAL       
    ALFA = config_get_double_value(kernel_config, "ALFA");
    TIEMPO_SUSPENSION = config_get_int_value(kernel_config, "TIEMPO_SUSPENSION");
    ESTIMACION_INICIAL = config_get_int_value(kernel_config, "ESTIMACION_INICIAL");

    conexiones_cpu = list_create();
    dispositivos_io = list_create();
    pthread_mutex_init(&mutex_dispositivos_io, NULL);
    proximo_id_io = 0;
    pthread_mutex_init(&mutex_proximo_id_io, NULL);
    
    //Variables para planificacion corto plazo   
    tiempo_ejecucion_actual = 0; 

    //Crear colas de planificación
    cola_new = squeue_create();
    cola_ready = squeue_create();
    cola_susp_ready = squeue_create();
    cola_susp_blocked = squeue_create();
    cola_blocked = squeue_create();
    cola_global_de_pcb = squeue_create();
    cola_global_bloqueados = squeue_create();

    //Inicializar semáforo para planificador de largo plazo
    sem_init(&sem_nuevo_proceso, 0, 0);
    sem_init(&sem_espacio_memoria, 0, 1);
    //Inicializar semáforo para planificador de corto plazo
    sem_init(&sem_procesos_en_ready, 0, 0);
    sem_init(&sem_cpu_libre, 0, 0);

    //Crear proceso inicial 
    t_pcb* proceso_inicial = crear_pcb(0, archivo_pseudocodigo, tamanio_proceso);    
    squeue_push(cola_new, proceso_inicial); // Agregar a la cola NEW (requerido por el diagrama de estados)
    squeue_push(cola_global_de_pcb, proceso_inicial);
    sem_post(&sem_nuevo_proceso);  // Notificar al planificador

    //Lanzar hilo planificador de largo plazo
    pthread_t hilo_planificador_largo_plazo;
    pthread_create(&hilo_planificador_largo_plazo, NULL, (void*)planificador_largo_plazo, (void*) ALGORITMO_INGRESO_A_READY); // pongo void para especificar que es puntero. despues en la funcion aclaro que es un char*

    //Lanzar hilo planificador de corto plazo
    pthread_t hilo_planificador_corto_plazo;
    pthread_create(&hilo_planificador_corto_plazo, NULL, (void*)planificador_corto_plazo, NULL);

    //Iniciar server de Kernel (sockets pasivos)
    fd_cpu_dispatch_listener = iniciar_servidor(PUERTO_ESCUCHA_DISPATCH, kernel_log_debug, "CPU: Dispatch");
    fd_cpu_interrupt_listener = iniciar_servidor(PUERTO_ESCUCHA_INTERRUPT, kernel_log_debug, "CPU: Interrupt");
    fd_io_listener = iniciar_servidor(PUERTO_ESCUCHA_IO, kernel_log_debug, "IO");

    //Atender los mensajes 
    pthread_t hilo_aceptador_dispatch, hilo_aceptador_interrupt;
    pthread_create(&hilo_aceptador_dispatch, NULL, aceptar_conexiones_dispatch, NULL);
    pthread_create(&hilo_aceptador_interrupt, NULL, aceptar_conexiones_interrupt, NULL);

    //Esperar conexiones (sockets activos)
    log_info(kernel_log, "Esperando a IO");
    pthread_t hilo_aceptador_io;
    pthread_create(&hilo_aceptador_io, NULL, aceptar_conexiones_io, NULL);

    log_debug(kernel_log_debug, "Esperando a CPU: Dispatch");
    //fd_cpu_dispatch = esperar_cliente(fd_cpu_dispatch_listener, kernel_log, "DISPATCH");
    
    log_debug(kernel_log_debug, "Esperando a CPU: Interrupt");
    //fd_cpu_interrupt = esperar_cliente(fd_cpu_interrupt_listener, kernel_log, "INTERRUPT");


    // Esperar a que terminen (cuando decidan finalizar)
    pthread_join(hilo_aceptador_dispatch, NULL);
    pthread_join(hilo_aceptador_interrupt, NULL);
    pthread_join(hilo_aceptador_io, NULL);

    //Esperar al planificador de largo plazo (opcional si nunca termina)
    pthread_join(hilo_planificador_largo_plazo, NULL);
    pthread_join(hilo_planificador_corto_plazo, NULL);

    return EXIT_SUCCESS;
}


// Conexión efímera con Memoria para iniciar el proceso
    /*fd_memoria = conectar_a_memoria();
    if (fd_memoria != -1) {
        //enviar_inicio_proceso_a_memoria(socket_memoria, tamanio_proceso);
        desconectar_de_memoria(fd_memoria);
    }*/


