#include <kernel.h>

sem_t sem_nuevo_proceso;    // Semáforo para notificar llegada de procesos a NEW
sem_t sem_espacio_memoria;  // Semáforo para notificar liberación de memoria

t_queue *cola_susp_ready;

void *planificador_largo_plazo_fifo();

int main(int argc, char* argv[]) {

    if (argc < 3) {
    fprintf(stderr, "Uso: %s [archivo_pseudocodigo] [tamanio_proceso]\n", argv[0]);
    return EXIT_FAILURE;
    }

    archivo_pseudocodigo = argv[1];
    tamanio_proceso = atoi(argv[2]);
    
    //Configuración
    kernel_config = iniciar_config("/home/utnso/tp-2025-1c-The-SysOps-Team/kernel/kernel_config.config"); 
    
    //Logs
    kernel_log = iniciar_logger("kernel.log", "KERNEL_LOG", 1, LOG_LEVEL_INFO);
    kernel_log_debug = iniciar_logger("kernel-debugging.log", "KERNEL_LOG", 0, LOG_LEVEL_DEBUG);

    //Valores de configuración
    IP_MEMORIA = config_get_string_value(kernel_config, "IP_MEMORIA");
    PUERTO_MEMORIA = config_get_string_value(kernel_config, "PUERTO_MEMORIA");
    PUERTO_ESCUCHA_DISPATCH = config_get_string_value(kernel_config, "PUERTO_ESCUCHA_DISPATCH");
    PUERTO_ESCUCHA_INTERRUPT = config_get_string_value(kernel_config, "PUERTO_ESCUCHA_INTERRUPT");
    PUERTO_ESCUCHA_IO = config_get_string_value(kernel_config, "PUERTO_ESCUCHA_IO");
    ALGORITMO_CORTO_PLAZO = config_get_string_value(kernel_config, "ALGORITMO_CORTO_PLAZO");
    ALGORITMO_INGRESO_A_READY = config_get_string_value(kernel_config, "ALGORITMO_INGRESO_A_READY");
    LOG_LEVEL = config_get_string_value(kernel_config, "LOG_LEVEL");             // CREO QUE ESTA MAL       
    ALFA = config_get_int_value(kernel_config, "ALFA");
    TIEMPO_SUSPENSION = config_get_int_value(kernel_config, "TIEMPO_SUSPENSION");
    ESTIMACION_INICIAL = config_get_int_value(kernel_config, "ESTIMACION_INICIAL");

    //Crear colas de planificación
    dispositivos_io = list_create();
    cola_new = queue_create();
    cola_ready = queue_create();
    cola_susp_ready = queue_create();

    //Inicializar semáforo para planificador de largo plazo
    sem_init(&sem_nuevo_proceso, 0, 0);
    sem_init(&sem_espacio_memoria, 0, 0);

    //Crear proceso inicial 
    t_pcb* proceso_inicial = crear_pcb(0, archivo_pseudocodigo, tamanio_proceso);    
    queue_push(cola_new, proceso_inicial); // Agregar a la cola NEW (requerido por el diagrama de estados)
    sem_post(&sem_nuevo_proceso);  // Notificar al planificador
    log_info(kernel_log, "## (%d) Se crea el proceso - Estado: NEW", proceso_inicial->pid); // Log obligatorio de creación de proceso

    //Lanzar hilo planificador de largo plazo
    pthread_t hilo_planificador_largo_plazo;
    pthread_create(&hilo_planificador_largo_plazo, NULL, (void*)planificador_largo_plazo_fifo, NULL);

    // Conexión efímera con Memoria para iniciar el proceso
    /*fd_memoria = conectar_a_memoria();
    if (fd_memoria != -1) {
        //enviar_inicio_proceso_a_memoria(socket_memoria, tamanio_proceso);
        desconectar_de_memoria(fd_memoria);
    }*/

    //Iniciar server de Kernel (sockets pasivos) !!OJO capaz deberiamos hacer lo del listener en todos nuestros servers para no marearnos
    fd_cpu_dispatch_listener = iniciar_servidor(PUERTO_ESCUCHA_DISPATCH, kernel_log, "CPU: Dispatch");
    fd_cpu_interrupt_listener = iniciar_servidor(PUERTO_ESCUCHA_INTERRUPT, kernel_log, "CPU: Interrupt");
    fd_io_listener = iniciar_servidor(PUERTO_ESCUCHA_IO, kernel_log, "IO");

    //Esperar conexiones (sockets activos)
    log_info(kernel_log, "Esperando a IO");
    fd_io = esperar_cliente(fd_io_listener, kernel_log, "IO");

    log_info(kernel_log, "Esperando a CPU: Dispatch");
    fd_cpu_dispatch = esperar_cliente(fd_cpu_dispatch_listener, kernel_log, "DISPATCH");
    
    log_info(kernel_log, "Esperando a CPU: Interrupt");
    fd_cpu_interrupt = esperar_cliente(fd_cpu_interrupt_listener, kernel_log, "INTERRUPT");

    //Atender los mensajes 
    pthread_t hilo_cpu_dispatch, hilo_cpu_interrupt, hilo_io;

    pthread_create(&hilo_cpu_dispatch, NULL, (void*)atender_kernel_cpu_dispatch, NULL);
    pthread_create(&hilo_cpu_interrupt, NULL, (void*)atender_kernel_cpu_interrupt, NULL);
    pthread_create(&hilo_io, NULL, (void*)atender_kernel_io, NULL);

    // Esperar a que terminen (cuando decidan finalizar)
    pthread_join(hilo_cpu_dispatch, NULL);
    pthread_join(hilo_cpu_interrupt, NULL);
    pthread_join(hilo_io, NULL);

    //Esperar al planificador de largo plazo (opcional si nunca termina)
    pthread_join(hilo_planificador_largo_plazo, NULL);

    return EXIT_SUCCESS;
}

void *planificador_largo_plazo_fifo() {
    // Esperar Enter para comenzar (estado STOP)
    printf("Presioná Enter para iniciar la planificación de largo plazo...\n");
    getchar(); // bloquea hasta Enter

    while (1) {
        sem_wait(&sem_nuevo_proceso); // Espera hasta que haya un proceso en NEW
        
        // --- PRIORIDAD 1: Reintentar SUSP_READY antes que NEW ---
        if (!queue_is_empty(cola_susp_ready)) {
            t_pcb* pcb = queue_peek(cola_susp_ready);
            if (solicitar_inicio_a_memoria(pcb->pid, pcb->tamanio_proceso)) {
                queue_pop(cola_susp_ready);
                pcb_cambio_estado(pcb, READY);
                queue_push(cola_ready, pcb);
                continue;  // Volver a verificar SUSP_READY
            }
        }

        // --- PRIORIDAD 2: Procesar NEW (FIFO) ---
       if (!queue_is_empty(cola_new)) {
            t_pcb* pcb = queue_peek(cola_new);
            log_info(kernel_log, "Intentando inicializar proceso PID: %d (tamaño: %zu)", pcb->pid, pcb->tamanio_proceso);
            if (solicitar_inicio_a_memoria(pcb->pid, pcb->tamanio_proceso)) {
                queue_pop(cola_new);
                pcb_cambio_estado(pcb, READY);
                queue_push(cola_ready, pcb);
            } else {
                log_info(kernel_log, "No hay espacio para PID %d. Esperando liberación...", pcb->pid);
                sem_wait(&sem_espacio_memoria);  // Esperar a que se libere memoria
            }
        } 
    }
    return NULL;    
}



bool solicitar_inicio_a_memoria(uint32_t pid, size_t tamanio) {
    //HACERRR --> OJO
    // tmb tiene que funcionar para los suspendidos
}


/*
Cada vez que se finaliza un proceso (libero memoria), se debería hacer: sem_post(&sem_espacio_memoria);  // Notificar al planificador
REVISAR TMB LA FUNCION FINALIZACIÓN DE PROCESOS XQ TMB ES LO QUE NOS TIRO DEEP SEEK
*/
// ========== FINALIZACIÓN DE PROCESOS ==========
/*void finalizar_proceso(t_pcb* pcb) {
    // 1. Liberar memoria (comunicación con Memoria)
    enviar_finalizacion_a_memoria(pcb->pid);
    
    // 2. Liberar PCB y recursos
    destruir_pcb(pcb);
    log_info(kernel_log, "Proceso PID %d finalizado. Recursos liberados.", pcb->pid);

    // 3. Notificar al planificador para reintentar cargar procesos
    sem_post(&sem_espacio_memoria);  // Importante: Avisa que hay espacio libre
}*/

/* REVISAR --> ESTO ES LO QUE TIRO DEEPSEEK PERO NI LO LEI

// ========== FUNCIÓN: ENVIAR FINALIZACIÓN A MEMORIA ==========
void enviar_finalizacion_a_memoria(uint32_t pid) {
    // 1. Conectar a Memoria (usando tu función existente)
    int socket_memoria = conectar_a_memoria();
    if (socket_memoria == -1) {
        log_error(kernel_log, "Error al conectar con Memoria para finalizar PID: %d", pid);
        return;
    }

    // 2. Crear paquete con el PID (usando tus utils)
    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pid);  // Serializar PID como uint32_t

    t_paquete* paquete = crear_paquete(FINALIZAR_PROCESO, buffer);  // Op_code definido en shared.h

    // 3. Enviar paquete (usando tu función existente)
    enviar_paquete(paquete, socket_memoria);

    // 4. Esperar ACK de Memoria (usando tu función recibir_paquete)
    t_paquete* respuesta = recibir_paquete(socket_memoria);
    
    if (respuesta != NULL && respuesta->codigo_operacion == ACK) {
        log_info(kernel_log, "Memoria confirmó liberación de PID: %d", pid);
    } else {
        log_error(kernel_log, "Fallo en liberar PID %d (sin ACK de Memoria)", pid);
    }

    // 5. Liberar recursos (usando tus funciones existentes)
    if (respuesta != NULL) destruir_paquete(respuesta);
    destruir_paquete(paquete);
    desconectar_de_memoria(socket_memoria);
}*/


