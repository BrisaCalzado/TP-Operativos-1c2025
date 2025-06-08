#include <kernel-planificacion.h>

void *planificador_largo_plazo(void* arg) {
    char* algoritmo = (char*)arg;

    // Esperar Enter para comenzar (estado STOP)
    printf("Presioná Enter para iniciar la planificación de largo plazo...\n");
    getchar();
    printf("Planificador de largo plazo iniciado.\n");

    while (1) {
        log_info(kernel_log, "Esperando proceso nuevo en NEW...");
        sem_wait(&sem_nuevo_proceso); // // Espera hasta que haya un proceso en NEW
        log_info(kernel_log, "Despertado: hay un proceso en NEW.");

        // Prioridad 1: Reintentar SUSP_READY antes que NEW
        if (!squeue_is_empty(cola_susp_ready)) {
            t_pcb* pcb = squeue_peek(cola_susp_ready);
            if (solicitar_inicio_a_memoria(pcb->pid, pcb->tamanio_proceso)) {
                pcb = squeue_pop(cola_susp_ready);
                pcb_cambio_estado(pcb, READY);
                squeue_push(cola_ready, pcb);
                sem_post(&sem_procesos_en_ready);
                continue; // Volver a verificar SUSP_READY --> lo pusimos para priorizar reintentar procesos de cola_susp_ready antes que mirar cola_new --> para que no vaya directo al if de la cola de new
            }
        }

        // Prioridad 2: Procesar NEW según algoritmo
        if (!squeue_is_empty(cola_new)) {
            if (strcmp(algoritmo, "FIFO") == 0) {
                manejar_fifo();
            } 
            else if (strcmp(algoritmo, "PMCP") == 0) {
                manejar_pmcp();
            }
        }
    }
    return NULL;
}

void manejar_fifo() {
    t_pcb* pcb = squeue_peek(cola_new);
    log_info(kernel_log, "Intentando inicializar proceso PID: %d (tamaño: %u)", pcb->pid, pcb->tamanio_proceso);
    
    if (solicitar_inicio_a_memoria(pcb->pid, pcb->tamanio_proceso)) {
        pcb = squeue_pop(cola_new);
        pcb_cambio_estado(pcb, READY);
        squeue_push(cola_ready, pcb);
        log_info(kernel_log, "Proceso PID %d encola en READY", pcb->pid);
        sem_post(&sem_procesos_en_ready);
    } 
    else {
        log_info(kernel_log, "No hay espacio para PID %d. Esperando liberación...", pcb->pid);
        sem_wait(&sem_espacio_memoria); // NO SE SI ESTA BIEN ESTO ACA O SI DEBERIA SER UN BREAK
    }
}

void manejar_pmcp() {
    // Buscar el proceso más pequeño
    t_pcb* mas_pequeno = NULL;
    uint32_t min_tam = UINT32_MAX;
    int index_pequeno = -1;
    int count = squeue_size(cola_new);
    
    for (int i = 0; i < count; i++) {
        t_pcb* current = squeue_get(cola_new, i);
        if (current->tamanio_proceso < min_tam) {
            mas_pequeno = current;
            min_tam = current->tamanio_proceso;
            index_pequeno = i;
        }
    }
    
    if (mas_pequeno) {
        if (solicitar_inicio_a_memoria(mas_pequeno->pid, mas_pequeno->tamanio_proceso)) {
            t_pcb* pcb_extraido = squeue_remove_at(cola_new, index_pequeno);
            pcb_cambio_estado(pcb_extraido, READY);
            squeue_push(cola_ready, pcb_extraido);
            sem_post(&sem_procesos_en_ready);
        } 
        else {
            log_info(kernel_log, "No hay espacio para PID %d. Esperando liberación...", mas_pequeno->pid); 
            sem_wait(&sem_espacio_memoria); // NO SE SI ESTA BIEN ESTO ACA O SI DEBERIA SER UN BREAK
        }
    }
}

bool solicitar_inicio_a_memoria(uint32_t pid, uint32_t tamanio_proceso) {
    log_info(kernel_log, "[MEM] Intentando conectar con Memoria para PID: %d", pid);
    
    int socket_memoria = conectar_a_memoria();
    if (socket_memoria == -1) {
        log_error(kernel_log, "Error al conectar con Memoria para iniciar proceso PID: %d", pid);
        return false;
    }

    log_info(kernel_log, "[MEM] Conectado con Memoria. Enviando solicitud de inicio para PID: %d", pid);

    // Crear y enviar la solicitud de inicio de proceso
    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pid);             // PID del proceso
    cargar_uint32_buffer(buffer, tamanio_proceso); // Tamaño del proceso

    t_paquete* paquete = crear_paquete(INICIAR_PROCESO, buffer);
    enviar_paquete(paquete, socket_memoria);
    destruir_paquete(paquete);  

    log_info(kernel_log, "[MEM] Solicitud enviada. Esperando respuesta...");

    // Esperar respuesta de la memoria
    t_paquete* respuesta = recibir_paquete(socket_memoria);
    if (respuesta == NULL) {
        log_error(kernel_log, "Error al recibir respuesta de Memoria para PID: %d", pid);
        desconectar_de_memoria(socket_memoria);
        return false;
    }
    log_info(kernel_log, "[MEM] Respuesta recibida. Código de operación: %d", respuesta->codigo_operacion);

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
void finalizar_proceso(t_pcb* pcb) {
    if (pcb == NULL) return;

    uint32_t pid = pcb->pid; // Guardar PID antes de liberar
    char* archivo = strdup(pcb->archivo_pseudocodigo); // Copiar nombre
    uint32_t tamanio = pcb->tamanio_proceso; // Copiar tamaño

    // 1. Calcular tiempo en el estado actual antes de finalizar
    pcb_cambio_estado(pcb, EXIT);  // Esto actualizará las métricas del estado anterior

    // 2. Liberar memoria (comunicación con Memoria)
    enviar_finalizacion_a_memoria(pid);
    
    // 3. Log de métricas
    log_info(kernel_log, "============================================");
    log_info(kernel_log, "MÉTRICAS DEL PROCESO PID: %d", pid);
    log_info(kernel_log, "Archivo: %s", archivo);
    log_info(kernel_log, "Tamaño: %u bytes", tamanio);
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
    free(archivo);
    
    log_info(kernel_log, "## PID %d - Finaliza el proceso.", pid);

    // 5. Notificar al planificador para reintentar cargar procesos
    sem_post(&sem_espacio_memoria);
    // NO SE SI VA ESE SEM_POST O SI VA sem_post(&sem_nuevo_proceso); O SI VAN LOS DOS, 
    // IMPPPPPPPP ---------
}

void enviar_finalizacion_a_memoria(uint32_t pid) {
    int socket_memoria = conectar_a_memoria();
    if (socket_memoria == -1) {
        log_error(kernel_log, "Error al conectar con Memoria para finalizar PID: %d", pid);
        return;
    }

    // 1. Crear y enviar paquete de finalización 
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
        
        t_pcb* pcb = squeue_peek(cola_ready);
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
            squeue_push(cola_ready, pcb); // FIFO: vuelve al final de la cola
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
            squeue_push(cola_ready, pcb);
            sem_post(&sem_procesos_en_ready);
            break;
    }
}