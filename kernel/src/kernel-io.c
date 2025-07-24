#include <kernel-io.h>

//EN TODOS LOS LUGARES EN EL CUAL EL ENUNCIADO DECIA QUE HABIA QUE PONER EL ESTADO EN EXIT, EN VEZ DE HACER pcb_cambio_estado(pcb, EXIT); LLAME A finalizar_proceso(pcb); PORQUE DE LA OTRA FORMA CAMBIO EL ESTADO Y NO PASA NADA

t_list* dispositivos_io;
pthread_mutex_t mutex_dispositivos_io;

void* atender_kernel_io(void* fd_io_ptr) {
    int fd_io = *(int*)fd_io_ptr;
    free(fd_io_ptr);

    // Handshake inicial: recibe nombre del IO
    t_paquete* paquete = recibir_paquete(fd_io);
    if (!paquete || paquete->codigo_operacion != HANDSHAKE_IO) {
        log_error(kernel_log, "Error en handshake IO");
        if (paquete) destruir_paquete(paquete);
        close(fd_io);
        return NULL;
    }

    
    char* nombre_io = extraer_string_buffer(paquete->buffer);
    destruir_paquete(paquete);

    // Crear dispositivo IO y agregar a la lista global
    t_dispositivo_io* nuevo = malloc(sizeof(t_dispositivo_io));
    nuevo->nombre = strdup(nombre_io);
    nuevo->fd = fd_io;
    nuevo->cola_bloqueados = squeue_create();
    nuevo->ocupado = false;
    pthread_mutex_init(&nuevo->mutex, NULL);

    // Asegurar y asignar un ID único
    pthread_mutex_lock(&mutex_proximo_id_io);
    nuevo->id_dispositivo = proximo_id_io++;
    pthread_mutex_unlock(&mutex_proximo_id_io);

    //aseguro la adicion a la lista global
    pthread_mutex_lock(&mutex_dispositivos_io);
    list_add(dispositivos_io, nuevo);
    pthread_mutex_unlock(&mutex_dispositivos_io);

    log_debug(kernel_log_debug, "Se conectó IO: %s (ID: %d)", nombre_io, nuevo->id_dispositivo);
    

    while(1) {
        int cod_op = recibir_operacion(fd_io);

        if (cod_op <= 0) { // Desconexión o error (0 es cierre gracioso, -1 es error)
            log_error(kernel_log, "Desconexión de IO: %s", nombre_io);
            eliminar_dispositivo_io(nombre_io); // Elimina de lista y desbloquea procesos esperando
            break;
        }

        switch (cod_op) {
            case FIN_IO: {
                t_paquete* fin = recibir_paquete(fd_io);
                if (fin) {
                    manejar_fin_io(nombre_io); // Libera y atiende próximos
                    destruir_paquete(fin);
                }
                break;
            }
            default:
                log_warning(kernel_log, "Operacion desconocida (%d) de IO: %s", cod_op, nombre_io);
                // No se debe salir, solo registrar el evento
                break;
        }
    }

    /*while(1) {
        t_paquete* fin = recibir_paquete(fd_io);
        if (paquete == NULL) {
            log_error(kernel_log_debug, "Desconexión de Kernel");
            break;
        }

        switch (fin->codigo_operacion) {
        case FIN_IO:
            char* nombre = extraer_string_buffer(fin->buffer);
            manejar_fin_io(nombre); // Libera y atiende próximos
            free(nombre);
            destruir_paquete(fin);
            break;
        
        default:  // OJO QUE METI ESTO COMO DEFAULT
            log_error(kernel_log, "Desconexion de IO: %s", nombre_io);
            // Elimina de lista y desbloquea procesos esperando
            eliminar_dispositivo_io(nombre_io);
            break;
        }
    }*/
/*    // Ciclo de atención de ese IO
   bool control_key = true;
    while (control_key) {
        int cod_op = recibir_operacion(fd_io);
        switch (cod_op) {
        case FIN_IO: {
            t_paquete* fin = recibir_paquete(fd_io);
            char* nombre = extraer_string_buffer(fin->buffer);
            manejar_fin_io(nombre); // Libera y atiende próximos
            free(nombre);
            destruir_paquete(fin);
            break;
        }
        case -1:
            log_error(kernel_log, "Desconexion de IO: %s", nombre_io);
            // Elimina de lista y desbloquea procesos esperando
            eliminar_dispositivo_io(nombre_io);
            control_key = false;
            break;
        default:
            log_warning(kernel_log, "Operacion desconocida de IO");
            break;
        }
    }*/
    close(fd_io);
    free(nombre_io);
    return NULL;

}

//kernel acepta muchas io, no una sola.
void* aceptar_conexiones_io(void* _) {
    while (1) {
        int fd_io = esperar_cliente(fd_io_listener, kernel_log, "IO");
        pthread_t hilo_io;
        int* fd_io_ptr = malloc(sizeof(int));
        *fd_io_ptr = fd_io;
        pthread_create(&hilo_io, NULL, atender_kernel_io, fd_io_ptr);
        pthread_detach(hilo_io);
    }
}

void manejar_fin_io(char* nombre_io) {
    t_dispositivo_io* io = buscar_dispositivo_io(nombre_io);
    if (!io) {
        log_error(kernel_log, "Dispositivo IO no encontrado: %s", nombre_io);
        return;
    }

    pthread_mutex_lock(&io->mutex);

    // 1. Desbloquear el proceso que terminó la IO
    if (io->proceso_actual != NULL) {
        t_pcb* pcb = io->proceso_actual;

        //remover_de_cola_por_pid(cola_blocked, pcb->pid);

        pthread_mutex_lock(&pcb->mutex);
        if (pcb->estado_actual == SUSP_BLOCKED) {
            pthread_mutex_unlock(&pcb->mutex);
            remover_de_cola_por_pid(cola_susp_blocked, pcb->pid);
            pcb_cambio_estado(pcb, SUSP_READY);
            squeue_push(cola_susp_ready, pcb);
        } else {
            pthread_mutex_unlock(&pcb->mutex);
            remover_de_cola_por_pid(cola_blocked, pcb->pid);
            pcb_cambio_estado(pcb, READY);
            squeue_push(cola_ready, pcb);

            for(int a = 0; a < squeue_size(cola_ready); a++) {
                t_pcb* aa = squeue_get(cola_ready, a);
                log_debug(kernel_log_debug, "Pids en COLA_READY: %d", aa->pid);
            }

            evaluar_desalojo_srt(pcb);
            sem_post(&sem_procesos_en_ready);
            log_info(kernel_log, "## (%d) Finalizó IO y pasa a READY", pcb->pid);
        }

        io->proceso_actual = NULL;
    }

    // 2. Atender el siguiente proceso en la cola, si existe
    if (!squeue_is_empty(io->cola_bloqueados)/*io->cola_bloqueados != NULL*/) {
        t_bloqueado_io* siguiente = (t_bloqueado_io*) squeue_pop(io->cola_bloqueados);
        enviar_pedido_a_io(io, siguiente->pcb->pid, siguiente->duracion_io);
        io->proceso_actual = siguiente->pcb;
        io->ocupado = true;
        log_debug(kernel_log_debug, "Proceso %d enviado a IO %s (ID: %d)", siguiente->pcb->pid, io->nombre, io->id_dispositivo);
        free(siguiente);
    } else {
        io->ocupado = false;
        log_debug(kernel_log_debug, "IO %s (ID: %d) quedó libre", io->nombre, io->id_dispositivo);
        sem_post(&sem_espacio_memoria);
        sem_post(&sem_nuevo_proceso);
    }
    pthread_mutex_unlock(&io->mutex);
}


t_dispositivo_io* buscar_dispositivo_io(char* nombre) {
    t_dispositivo_io* disp_libre = NULL;
    t_dispositivo_io* disp_cola_corta = NULL;
    int cola_mas_corta = -1;

    pthread_mutex_lock(&mutex_dispositivos_io);

    for (int i = 0; i < list_size(dispositivos_io); i++) {
        t_dispositivo_io* io = list_get(dispositivos_io, i);
        if (strcmp(io->nombre, nombre) == 0) {
            if (!io->ocupado) {
                disp_libre = io;
                break; 
            } else {
                int size_cola = squeue_size(io->cola_bloqueados);
                if (disp_cola_corta == NULL || size_cola < cola_mas_corta) {
                    disp_cola_corta = io;
                    cola_mas_corta = size_cola;
                }
            }
        }
    }

    pthread_mutex_unlock(&mutex_dispositivos_io);

    if (disp_libre != NULL) {
        return disp_libre;
    } else {
        return disp_cola_corta;
    }
}


void enviar_pedido_a_io(t_dispositivo_io* io, int pid, int duracion) {
    t_buffer* buffer = crear_buffer();
    cargar_int_buffer(buffer, pid);
    cargar_int_buffer(buffer, duracion);
    t_paquete* paquete = crear_paquete(PAQUETE, buffer);
    enviar_paquete(paquete, io->fd);
    destruir_paquete(paquete);
    io->ocupado = true;
}

void eliminar_dispositivo_io(char* nombre) {
    pthread_mutex_lock(&mutex_dispositivos_io);
    int idx = -1;
    for (int i = 0; i < list_size(dispositivos_io); i++) {
        t_dispositivo_io* io = list_get(dispositivos_io, i);
        if (strcmp(io->nombre, nombre) == 0) {
            idx = i;
            break;
        }
    }
    if (idx != -1) {
        t_dispositivo_io* io = list_remove(dispositivos_io, idx);
        pthread_mutex_lock(&io->mutex);
        
        // 1. Proceso actual en ejecución
        if (io->proceso_actual != NULL) {
            //pcb_cambio_estado(io->proceso_actual, EXIT);
            finalizar_proceso(io->proceso_actual);
            log_warning(kernel_log_debug, "Proceso %d a EXIT por desconexión IO: %s, (ID: %d)", 
                       io->proceso_actual->pid, nombre, io->id_dispositivo);
        }
        
        // 2. Procesos en cola de espera
        while (!squeue_is_empty(io->cola_bloqueados)) {
            t_bloqueado_io* bloqueado = squeue_pop(io->cola_bloqueados);
            //pcb_cambio_estado(bloqueado->pcb, EXIT);
            finalizar_proceso(bloqueado->pcb);
            log_warning(kernel_log, "Proceso %d a EXIT por desconexión IO: %s (ID: %d)", bloqueado->pcb->pid, nombre, io->id_dispositivo);
            free(bloqueado);
        }
        pthread_mutex_unlock(&io->mutex);
        pthread_mutex_destroy(&io->mutex);
        squeue_destroy(io->cola_bloqueados);
        free(io->nombre);
        free(io);
    }
    pthread_mutex_unlock(&mutex_dispositivos_io);
}