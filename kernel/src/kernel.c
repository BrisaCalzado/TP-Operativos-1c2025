#include <kernel.h>

sem_t sem_nuevo_proceso;    // Semáforo para notificar llegada de procesos a NEW
sem_t sem_espacio_memoria;  // Semáforo para notificar liberación de memoria
sem_t sem_procesos_en_ready;  // Semáforo para notificar procesos en READY

t_queue *cola_susp_ready;

void *planificador_largo_plazo_fifo();
bool solicitar_inicio_a_memoria(uint32_t pid, uint32_t tamanio_proceso);
void finalizar_proceso(t_pcb* pcb);
void enviar_finalizacion_a_memoria(uint32_t pid);

void *planificador_corto_plazo_fifo();
void enviar_proceso_a_cpu(t_pcb* pcb);
t_respuesta_cpu recibir_respuesta_cpu();
void procesar_respuesta_cpu(t_pcb* pcb, t_respuesta_cpu respuesta);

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
    //Inicializar semáforo para planificador de corto plazo
    sem_init(&sem_procesos_en_ready, 0, 0);

    //Crear proceso inicial 
    t_pcb* proceso_inicial = crear_pcb(0, archivo_pseudocodigo, tamanio_proceso);    
    queue_push(cola_new, proceso_inicial); // Agregar a la cola NEW (requerido por el diagrama de estados)
    sem_post(&sem_nuevo_proceso);  // Notificar al planificador
    log_info(kernel_log, "## (%d) Se crea el proceso - Estado: NEW", proceso_inicial->pid); // Log obligatorio de creación de proceso

    //Lanzar hilo planificador de largo plazo
    pthread_t hilo_planificador_largo_plazo;
    pthread_create(&hilo_planificador_largo_plazo, NULL, (void*)planificador_largo_plazo_fifo, NULL);

    //Lanzar hilo planificador de corto plazo
    pthread_t hilo_planificador_corto_plazo;
    pthread_create(&hilo_planificador_corto_plazo, NULL, (void*)planificador_corto_plazo_fifo, NULL);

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
                sem_post(&sem_procesos_en_ready);
                continue;  // Volver a verificar SUSP_READY --> lo pusimos para priorizar reintentar procesos de cola_susp_ready antes que mirar cola_new --> para que no vaya directo al if de la cola de new
            }
        }

        // --- PRIORIDAD 2: Procesar NEW (FIFO) ---
       if (!queue_is_empty(cola_new)) {
            t_pcb* pcb = queue_peek(cola_new);
            log_info(kernel_log, "Intentando inicializar proceso PID: %d (tamaño: %u)", pcb->pid, pcb->tamanio_proceso);
            if (solicitar_inicio_a_memoria(pcb->pid, pcb->tamanio_proceso)) {
                queue_pop(cola_new);
                pcb_cambio_estado(pcb, READY);
                queue_push(cola_ready, pcb);
                sem_post(&sem_procesos_en_ready);
            } else {
                log_info(kernel_log, "No hay espacio para PID %d. Esperando liberación...", pcb->pid);
                sem_wait(&sem_espacio_memoria);  // Esperar a que se libere memoria
            }
        } 
    }
    return NULL;    
}

bool solicitar_inicio_a_memoria(uint32_t pid, uint32_t tamanio_proceso) {
    int socket_memoria = conectar_a_memoria();
    if (socket_memoria == -1) {
        log_error(kernel_log, "Error al conectar con Memoria para iniciar proceso PID: %d", pid);
        return false;
    }

    // Crear y enviar la solicitud de inicio de proceso
    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pid);             // PID del proceso
    cargar_uint32_buffer(buffer, tamanio_proceso); // Tamaño del proceso

    t_paquete* paquete = crear_paquete(INICIAR_PROCESO, buffer);
    enviar_paquete(paquete, socket_memoria);
    destruir_paquete(paquete);  

    // Esperar respuesta de la memoria
    t_paquete* respuesta = recibir_paquete(socket_memoria);
    if (respuesta == NULL) {
        log_error(kernel_log, "Error al recibir respuesta de Memoria para PID: %d", pid);
        desconectar_de_memoria(socket_memoria);
        return false;
    }

    bool resultado = false;
    if (respuesta->codigo_operacion == RESPUESTA_INICIO_PROCESO) {
        resultado = extraer_int_buffer(respuesta->buffer);
        if (resultado) {
            log_info(kernel_log, "Memoria aceptó iniciar proceso PID: %d", pid);
        } else {
            log_info(kernel_log, "Memoria rechazó iniciar proceso PID: %d (sin espacio suficiente)", pid);
        }
    } else {
        log_error(kernel_log, "Respuesta inesperada de Memoria para PID: %d. Código: %d", 
                 pid, respuesta->codigo_operacion);
    }

    destruir_paquete(respuesta);
    desconectar_de_memoria(socket_memoria);
    return resultado;
}
    
    // tmb tiene que funcionar para los suspendidos



/*
Cada vez que se finaliza un proceso (libero memoria), se debería hacer: sem_post(&sem_espacio_memoria);  // Notificar al planificador
*/
// ========== FINALIZACIÓN DE PROCESOS ==========
void finalizar_proceso(t_pcb* pcb) {
    if (pcb == NULL) return;

    // 1. Calcular tiempo en el estado actual antes de finalizar
    pcb_cambio_estado(pcb, EXIT);  // Esto actualizará las métricas del estado anterior

    // 2. Liberar memoria (comunicación con Memoria)
    enviar_finalizacion_a_memoria(pcb->pid);
    
    // 3. Log de métricas
    log_info(kernel_log, "============================================");
    log_info(kernel_log, "MÉTRICAS DEL PROCESO PID: %d", pcb->pid);
    log_info(kernel_log, "Archivo: %s", pcb->archivo_pseudocodigo);
    log_info(kernel_log, "Tamaño: %u bytes", pcb->tamanio_proceso);
    log_info(kernel_log, "--------------------------------------------");
    
    // Log de cada estado
    const char* nombres_estados[] = {"NEW", "READY", "EXEC", "BLOCKED", "SUSP_READY", "SUSP_BLOCKED", "EXIT"};
    
    for (int i = 0; i < 7; i++) {
        log_info(kernel_log, "Estado %s:", nombres_estados[i]);
        log_info(kernel_log, "  - Veces ingresado: %u", pcb->contador_estados[i]);
        log_info(kernel_log, "  - Tiempo acumulado: %u ms", pcb->tiempo_estados[i]);
    }
    
    // Calcular tiempo total de vida del proceso
    uint32_t tiempo_total = 0;
    for (int i = 0; i < 7; i++) {
        tiempo_total += pcb->tiempo_estados[i];
    }
    log_info(kernel_log, "--------------------------------------------");
    log_info(kernel_log, "TIEMPO TOTAL DE VIDA: %u ms", tiempo_total);
    log_info(kernel_log, "============================================");

    // 4. Liberar PCB y recursos
    destruir_pcb(pcb);
    log_info(kernel_log, "Proceso PID %d finalizado. Recursos liberados.", pcb->pid);

    // 5. Notificar al planificador para reintentar cargar procesos
    sem_post(&sem_espacio_memoria);
}



// ========== FUNCIÓN: ENVIAR FINALIZACIÓN A MEMORIA ==========
void enviar_finalizacion_a_memoria(uint32_t pid) {
    int socket_memoria = conectar_a_memoria();
    if (socket_memoria == -1) {
        log_error(kernel_log, "Error al conectar con Memoria para finalizar PID: %d", pid);
        return;
    }

    // 1. Crear y enviar paquete de finalización (igual que solicitar_inicio_a_memoria)
    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pid);  // Solo necesitamos enviar el PID

    t_paquete* paquete = crear_paquete(FINALIZAR_PROCESO, buffer);
    enviar_paquete(paquete, socket_memoria);
    destruir_paquete(paquete);  // Liberamos el paquete después de enviar

    // 2. Esperar respuesta 
    t_paquete* respuesta = recibir_paquete(socket_memoria);
    if (respuesta == NULL) {
        log_error(kernel_log, "No se recibió respuesta de Memoria para PID: %d", pid);
    } else {
        // Podemos verificar el código de operación si queremos
        if (respuesta->codigo_operacion == RESPUESTA_FIN_PROCESO) {
            int resultado = extraer_int_buffer(respuesta->buffer);
            log_info(kernel_log, "Memoria %s la liberación de PID: %d", resultado ? "confirmó" : "rechazó", pid);
        }
        destruir_paquete(respuesta);
    }

    desconectar_de_memoria(socket_memoria);
}


// -------------------CORTO PLAZO
void *planificador_corto_plazo_fifo() {
    log_info(kernel_log, "Iniciando planificador de corto plazo FIFO");

    while (1) {
        sem_wait(&sem_procesos_en_ready);  // Espera bloqueante hasta que haya procesos
        
        t_pcb* pcb = queue_peek(cola_ready);
        pcb_cambio_estado(pcb, EXEC);
        log_info(kernel_log, "## (%d) - Proceso seleccionado para ejecución", pcb->pid);
            
        // Enviar proceso a CPU
        enviar_proceso_a_cpu(pcb);
            
        // Esperar respuesta de la CPU 
        t_respuesta_cpu respuesta = recibir_respuesta_cpu();

        // Procesar la respuesta
        procesar_respuesta_cpu(pcb, respuesta);
    }
    return NULL;
}

void enviar_proceso_a_cpu(t_pcb* pcb) {
    log_info(kernel_log, "Enviando proceso PID %d a CPU (PC: %d)", pcb->pid, pcb->program_counter);
    
    // Crear y enviar paquete a CPU
    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pcb->pid);
    cargar_uint32_buffer(buffer, pcb->program_counter);
    
    t_paquete* paquete = crear_paquete(DISPATCH_PROCESO, buffer);
    enviar_paquete(paquete, fd_cpu_dispatch);
    destruir_paquete(paquete);
}

t_respuesta_cpu recibir_respuesta_cpu() {
    t_respuesta_cpu respuesta;
    t_paquete* paquete = recibir_paquete(fd_cpu_dispatch);
    
    if (paquete == NULL || paquete->codigo_operacion != RESPUESTA_DISPATCH) {
        log_error(kernel_log, "Error al recibir respuesta de CPU");
        respuesta.motivo = ERROR_PROCESO;
        return respuesta;
    }
    
    respuesta.pid = extraer_uint32_buffer(paquete->buffer);
    respuesta.pc_actualizado = extraer_uint32_buffer(paquete->buffer);
    respuesta.motivo = extraer_uint32_buffer(paquete->buffer);
    
    destruir_paquete(paquete);
    return respuesta;
}

void procesar_respuesta_cpu(t_pcb* pcb, t_respuesta_cpu respuesta) {
    // Verificar que el PID coincida
    if (pcb->pid != respuesta.pid) {
        log_error(kernel_log, "Error: PID de respuesta no coincide (%d != %d)",  pcb->pid, respuesta.pid);
        return;
    }
    
    // Actualizar PC del proceso
    pcb->program_counter = respuesta.pc_actualizado;
    
    // Manejar según el motivo de devolución
    switch (respuesta.motivo) {
        case FIN_INSTRUCCION:
            log_info(kernel_log, "## (%d) - Proceso devuelto por FIN_INSTRUCCION", pcb->pid);
            pcb_cambio_estado(pcb, READY);
            queue_push(cola_ready, pcb); // FIFO: vuelve al final de la cola
            sem_post(&sem_procesos_en_ready);
            break;
            
        case INTERRUPCION_IO:
            log_info(kernel_log, "## (%d) - Proceso devuelto por INTERRUPCION_IO", pcb->pid);
            pcb_cambio_estado(pcb, BLOCKED);
            // Aquí deberías agregarlo a la cola de I/O correspondiente
            break;
            
        case FIN_PROCESO:
            log_info(kernel_log, "## (%d) - Proceso devuelto por FIN_PROCESO", pcb->pid);
            finalizar_proceso(pcb);
            break;
            
        default:
            log_info(kernel_log, "## (%d) - Motivo de devolución desconocido: %d", pcb->pid, respuesta.motivo);
            pcb_cambio_estado(pcb, READY);
            queue_push(cola_ready, pcb);
            sem_post(&sem_procesos_en_ready);
            break;
    }
}


// hacer mutex para las coleas
/*
5. Multiprocesamiento y concurrencia
Si vas a tener múltiples procesos accediendo a cola_new, cola_ready y cola_susp_ready, deberías considerar usar mutexes para evitar condiciones de carrera.
*/


