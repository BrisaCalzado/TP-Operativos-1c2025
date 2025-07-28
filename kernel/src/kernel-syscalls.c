# include <kernel-syscalls.h>
# include <kernel-io.h>

//EN TODOS LOS LUGARES EN EL CUAL EL ENUNCIADO DECIA QUE HABIA QUE PONER EL ESTADO EN EXIT, EN VEZ DE HACER pcb_cambio_estado(pcb, EXIT); LLAME A finalizar_proceso(pcb); PORQUE DE LA OTRA FORMA CAMBIO EL ESTADO Y NO PASA NADA

void syscall_dump_memory(t_pcb* pcb) {
    int socket = conectar_a_memoria();
    if (socket == -1) {
        log_error(kernel_log, "Error al conectar con memoria para DUMP_MEMORY");
        //pcb_cambio_estado(pcb, EXIT);
        finalizar_proceso(pcb); // llamo a esta funcion que le cambia de estado a exit
        return;
    }
    
    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pcb->pid);
    
    t_paquete* paquete = crear_paquete(DUMP_MEMORY, buffer);
    enviar_paquete(paquete, socket);
    destruir_paquete(paquete);

    pcb_cambio_estado(pcb, BLOCKED);
    squeue_push(cola_blocked, pcb);
    log_debug(kernel_log_debug, "PID %d bloqueado por DUMP_MEMORY", pcb->pid);

    //Esperar respuesta --> puse que no me mando info aparte del code op, si en memoria ponen algo mas lo debo modificar, osea extraerlo (si es necesario)
    t_paquete* respuesta = recibir_paquete(socket);
    if (respuesta -> codigo_operacion == DUMP_MEMORY_OK) {
        uint32_t exito = extraer_uint32_buffer(respuesta->buffer);
        if (exito == 1){
        log_debug(kernel_log_debug, "## (%d) - DUMP_MEMORY completado", pcb->pid);
        remover_de_cola_por_pid(cola_blocked, pcb->pid);
        pcb_cambio_estado(pcb, READY);
        squeue_push(cola_ready, pcb);

        for(int a = 0; a < squeue_size(cola_ready); a++) {
            t_pcb* aa = squeue_get(cola_ready, a);
            log_debug(kernel_log_debug, "Pids en COLA_READY: %d | EI: %f", aa->pid, aa->estimacion_rafaga);
        }

        evaluar_desalojo_srt(pcb);
        sem_post(&sem_procesos_en_ready);
        } else {
        log_error(kernel_log, "## (%d) - Error en DUMP_MEMORY", pcb->pid);
        
        //saco el proceso de la cola de bloqueados antes de finalizarlo
        remover_de_cola_por_pid(cola_blocked, pcb->pid);
        
        //pcb_cambio_estado(pcb, EXIT);
        finalizar_proceso(pcb);
    }

    desconectar_de_memoria(socket);
}}

void syscall_init_proc(char* archivo, uint32_t tamanio) {
    // Crear nuevo PCB
    static uint32_t next_pid = 1;
    t_pcb* nuevo = crear_pcb(next_pid++, archivo, tamanio); 
    /*
    next_pid++ hace dos cosas: 
        1) Usa el valor actual de next_pid para crear el PCB, 
        2)Luego incrementa next_pid en 1 para la próxima llamada
    */
    
    // Agregar a cola NEW
    squeue_push(cola_new, nuevo);
    squeue_push(cola_global_de_pcb, nuevo);
    sem_post(&sem_nuevo_proceso);
    sem_post(&sem_espacio_memoria); 
}

void syscall_io(t_pcb* pcb, char* dispositivo, uint32_t tiempo) {
    // 1. Buscar dispositivo IO
    t_dispositivo_io* disp = buscar_dispositivo_io(dispositivo);//valido dispositivo sino finalizar proceso
    if (disp == NULL) {
        log_error(kernel_log, "Dispositivo %s no encontrado", dispositivo);
        //pcb_cambio_estado(pcb, EXIT);
        finalizar_proceso(pcb);
        return;
    }

    // 2. Cambiar estado a BLOCKED
    pcb_cambio_estado(pcb, BLOCKED);
    squeue_push(cola_blocked, pcb);
    //log_info(kernel_log, "## (%d) - Bloqueado por IO: %s", pcb->pid, dispositivo);

    // 3. Estructura para bloquear el proceso
    t_bloqueado_io* bloqueado = malloc(sizeof(t_bloqueado_io));
    bloqueado->pcb = pcb;
    bloqueado->duracion_io = tiempo;
        
    // 4. Manejar cola de IO //Si está ocupado, el proceso se encola.
    //Si está libre, se envía inmediatamente el pedido al módulo IO.
    pthread_mutex_lock(&disp->mutex);
    if (disp->ocupado) {
        squeue_push(disp->cola_bloqueados, bloqueado); //var compartida
        log_debug(kernel_log_debug, "PID %d en cola de %s (ID: %d)", pcb->pid, dispositivo, disp->id_dispositivo);
        for (int h = 0; h < squeue_size(disp->cola_bloqueados); h++) {
            t_bloqueado_io* bloqueado_en_cola = squeue_get(disp->cola_bloqueados, h);
            if (bloqueado_en_cola != NULL && bloqueado_en_cola->pcb != NULL) {
                log_debug(kernel_log_debug, "  - PID %d esperando en IO %s (duración: %d)", 
                    bloqueado_en_cola->pcb->pid, dispositivo, bloqueado_en_cola->duracion_io);
            }
        }
    } else {
        disp->ocupado = true; //var compartida
        disp->proceso_actual = pcb; //var compartida
        log_info(kernel_log, "## (%d) - Bloqueado por IO: %s", pcb->pid, dispositivo);
        enviar_pedido_a_io(disp, pcb->pid, tiempo);
        log_debug(kernel_log_debug, "PID %d enviado directamente a IO %s (ID: %d)", pcb->pid, dispositivo, disp->id_dispositivo);
        free(bloqueado);
    }
    pthread_mutex_unlock(&disp->mutex);

    // 5. Crear hilo de mediano plazo para este proceso
    pthread_t hilo_planificador_mediano_plazo;
    pthread_create(&hilo_planificador_mediano_plazo, NULL, (void*)planificador_mediano_plazo, (void*)pcb);
    pthread_detach(hilo_planificador_mediano_plazo);
}

void syscall_exit(t_pcb* pcb) {
    finalizar_proceso(pcb);
}

/*
void manejar_syscall(t_pcb* pcb, char* tipo_syscall, t_buffer* buffer) {
    if (strcmp(tipo_syscall, "INIT_PROC") == 0) {
        char* archivo = extraer_string_buffer(buffer);
        uint32_t tamanio = extraer_uint32_buffer(buffer);
        syscall_init_proc(archivo, tamanio);
        free(archivo);
    }
    else if (strcmp(tipo_syscall, "IO") == 0) {
        char* dispositivo = extraer_string_buffer(buffer);
        uint32_t tiempo = extraer_uint32_buffer(buffer);
        syscall_io(pcb, dispositivo, tiempo);
        free(dispositivo);
    }
    else if (strcmp(tipo_syscall, "DUMP_MEMORY") == 0) {
        syscall_dump_memory(pcb);
    }
    else if (strcmp(tipo_syscall, "EXIT") == 0) {
        syscall_exit(pcb);
    }
}

// Implementación de cada syscall
void syscall_init_proc(char* archivo, uint32_t tamanio) {
    // Crear nuevo PCB
    static uint32_t next_pid = 1;
    t_pcb* nuevo = crear_pcb(next_pid++, archivo, tamanio); 
    
    //next_pid++ hace dos cosas: 
      //  1) Usa el valor actual de next_pid para crear el PCB, 
        //2)Luego incrementa next_pid en 1 para la próxima llamada
    
    // Agregar a cola NEW
    squeue_push(cola_new, nuevo);
    sem_post(&sem_nuevo_proceso);
}  */


/*
void syscall_dump_memory(t_pcb* pcb) {
    int socket = conectar_a_memoria();
    if (socket == -1) {
        log_error(kernel_log, "Error al conectar con memoria para DUMP_MEMORY");
        pcb_cambio_estado(pcb, EXIT);
        return;
    }
    
    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pcb->pid);
    
    t_paquete* paquete = crear_paquete(DUMP_MEMORY, buffer);
    enviar_paquete(paquete, socket);
    destruir_paquete(paquete);

    pcb_cambio_estado(pcb, BLOCKED);
    log_info(kernel_log, "PID %d bloqueado por DUMP_MEMORY", pcb->pid);

    //Esperar respuesta --> puse que no me mando info aparte del code op, si en memoria ponen algo mas lo debo modificar, osea extraerlo (si es necesario)
    t_paquete* respuesta = recibir_paquete(socket);
    if (respuesta -> codigo_operacion == DUMP_MEMORY_OK) {
        log_info(kernel_log, "## (%d) - DUMP_MEMORY completado", pcb->pid);
        pcb_cambio_estado(pcb, READY);
        squeue_push(cola_ready, pcb);
        evaluar_desalojo_srt(pcb);
        sem_post(&sem_procesos_en_ready);
    } else {
        log_error(kernel_log, "## (%d) - Error en DUMP_MEMORY", pcb->pid);
        pcb_cambio_estado(pcb, EXIT);
    }

    desconectar_de_memoria(socket);
}

void syscall_io(t_pcb* pcb, char* dispositivo, uint32_t tiempo) {
    log_info(kernel_log, "## (%d) - Bloqueado por IO: %s", pcb->pid, dispositivo);
    
    // 1. Buscar dispositivo IO
    t_dispositivo_io* disp = buscar_dispositivo_io(dispositivo);
    if (disp == NULL) {
        log_error(kernel_log, "Dispositivo %s no encontrado", dispositivo);
        pcb_cambio_estado(pcb, EXIT);
        return;
    }

    // 2. Cambiar estado a BLOCKED
    pcb_cambio_estado(pcb, BLOCKED);

    // 3. Crear estructura de bloqueo
    t_bloqueado_io* bloqueado = malloc(sizeof(t_bloqueado_io));
    bloqueado->pcb = pcb;
    bloqueado->duracion_io = tiempo;
        
    // 4. Manejar cola de IO
    pthread_mutex_lock(&disp->mutex);
    if (disp->ocupado) {
        squeue_push(disp->cola_bloqueados, bloqueado);
        log_info(kernel_log, "PID %d en cola de %s", pcb->pid, dispositivo);
    } else {
        disp->ocupado = true;
        disp->proceso_actual = pcb;
        enviar_pedido_a_io(disp, pcb->pid, tiempo);
        log_info(kernel_log, "PID %d enviado directamente a IO %s", pcb->pid, dispositivo);
    }
    pthread_mutex_unlock(&disp->mutex);
}*/