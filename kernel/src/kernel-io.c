#include <kernel-io.h>

//EN TODOS LOS LUGARES EN EL CUAL EL ENUNCIADO DECIA QUE HABIA QUE PONER EL ESTADO EN EXIT, EN VEZ DE HACER pcb_cambio_estado(pcb, EXIT); LLAME A finalizar_proceso(pcb); PORQUE DE LA OTRA FORMA CAMBIO EL ESTADO Y NO PASA NADA

/*t_list* dispositivos_io;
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

    // se crea dispositivo IO y se agrega a la lista global
    t_dispositivo_io* nuevo = malloc(sizeof(t_dispositivo_io));
    nuevo->nombre = strdup(nombre_io);
    nuevo->fd = fd_io;
    nuevo->cola_bloqueados = squeue_create();
    nuevo->ocupado = false;
    pthread_mutex_init(&nuevo->mutex, NULL);

    // le puse un id para que sean mas faciles los logs
    pthread_mutex_lock(&mutex_proximo_id_io);
    nuevo->id_dispositivo = proximo_id_io++;
    pthread_mutex_unlock(&mutex_proximo_id_io);

    pthread_mutex_lock(&mutex_dispositivos_io);
    list_add(dispositivos_io, nuevo);
    pthread_mutex_unlock(&mutex_dispositivos_io);

    log_warning(kernel_log_debug, "Se conectó IO: %s (ID: %d)", nombre_io, nuevo->id_dispositivo);
    
    free(nombre_io);

    while(1) {

        t_paquete* fin = recibir_paquete(fd_io);
        if (fin == NULL) {
            log_error(kernel_log_debug, "Desconexión de IO: %s (ID: %d)", nuevo->nombre, nuevo->id_dispositivo);
            eliminar_dispositivo_io_por_fd(fd_io);
            break;
        }

        switch (fin->codigo_operacion) {
        case FIN_IO:
            char* nombre = extraer_string_buffer(fin->buffer);
            uint32_t pid = extraer_uint32_buffer(fin->buffer);
            log_warning(kernel_log_debug, "llego paquete fin io, pid: %d, (ID: %d)", pid, nuevo->id_dispositivo);
            manejar_fin_io(nuevo); // Liberamos y atiendemos a los proximos
            free(nombre);
            destruir_paquete(fin);
            break;
        
        default:  
            log_error(kernel_log, "Paquete desconocido de IO: %s, codigo: %d", nuevo->nombre, fin->codigo_operacion);
            destruir_paquete(fin);
            break;
        }
    }

    close(fd_io);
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

void manejar_fin_io(t_dispositivo_io* io_que_finalizo) {
    // recibo la instancia específica del dispositivo, para no tener que buscarla
    t_dispositivo_io* io = io_que_finalizo;

    if (!io) { 
        log_error(kernel_log, "Dispositivo IO NULL en manejar_fin_io");
        return;
    }

    pthread_mutex_lock(&io->mutex);

    // desbloquear el proceso que terminó la IO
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
            log_info(kernel_log, "## (%d) Finalizó IO y pasa a READY", pcb->pid);
            pcb_cambio_estado(pcb, READY);
            squeue_push(cola_ready, pcb);

            for(int a = 0; a < squeue_size(cola_ready); a++) {
                t_pcb* aa = squeue_get(cola_ready, a);
                log_debug(kernel_log_debug, "Pids en COLA_READY: %d | EI: %f", aa->pid, aa->estimacion_rafaga);
            }

            evaluar_desalojo_srt(pcb);
            sem_post(&sem_procesos_en_ready);
        }

        io->proceso_actual = NULL;
    }

    // atender el siguiente proceso en la cola, solo si existe
    if (!squeue_is_empty(io->cola_bloqueados)) {
        t_bloqueado_io* siguiente = (t_bloqueado_io*) squeue_pop(io->cola_bloqueados);
        enviar_pedido_a_io(io, siguiente->pcb->pid, siguiente->duracion_io);
        io->proceso_actual = siguiente->pcb;
        io->ocupado = true;
        log_info(kernel_log, "## (%d) - Bloqueado por IO: %s", siguiente->pcb->pid, io->nombre);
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

t_dispositivo_io* buscar_dispositivo_io(char* nombre, t_dispositivo_io* io_a_excluir) {
    t_dispositivo_io* mejor_disp = NULL;
    int cola_mas_corta = -1;

    pthread_mutex_lock(&mutex_dispositivos_io);

    for (int i = 0; i < list_size(dispositivos_io); i++) {
        t_dispositivo_io* io = list_get(dispositivos_io, i);
        if (io != io_a_excluir && strcmp(io->nombre, nombre) == 0) {
            if (!io->ocupado) {
                if (mejor_disp == NULL || squeue_size(io->cola_bloqueados) < cola_mas_corta) {
                     mejor_disp = io;
                     cola_mas_corta = squeue_size(io->cola_bloqueados);
                }
            } else {
                int size_cola = squeue_size(io->cola_bloqueados);
                if (mejor_disp == NULL || size_cola < cola_mas_corta) {
                    mejor_disp = io;
                    cola_mas_corta = size_cola;
                }
            }
        }
    }

    pthread_mutex_unlock(&mutex_dispositivos_io);

    return mejor_disp;
}


void enviar_pedido_a_io(t_dispositivo_io* io, int pid, int duracion) {
    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pid);
    cargar_int_buffer(buffer, duracion);
    t_paquete* paquete = crear_paquete(PAQUETE, buffer);
    enviar_paquete(paquete, io->fd);
    destruir_paquete(paquete);
    io->ocupado = true;
}

t_dispositivo_io* buscar_dispositivo_io_por_fd(int fd) {
    pthread_mutex_lock(&mutex_dispositivos_io);
    for (int i = 0; i < list_size(dispositivos_io); i++) {
        t_dispositivo_io* io = list_get(dispositivos_io, i);
        if (io->fd == fd) {
            pthread_mutex_unlock(&mutex_dispositivos_io);
            return io;
        }
    }
    pthread_mutex_unlock(&mutex_dispositivos_io);
    return NULL;
}

void eliminar_dispositivo_io_por_fd(int fd) {
    pthread_mutex_lock(&mutex_dispositivos_io);

    int idx = -1;
    t_dispositivo_io* io_a_eliminar = NULL;

    for (int i = 0; i < list_size(dispositivos_io); i++) {
        t_dispositivo_io* io = list_get(dispositivos_io, i);
        if (io->fd == fd) {
            idx = i;
            io_a_eliminar = io;
            break;
        }
    }

    if (idx == -1 || io_a_eliminar == NULL) {
        pthread_mutex_unlock(&mutex_dispositivos_io);
        return; 
    }

    pthread_mutex_unlock(&mutex_dispositivos_io);

    pthread_mutex_lock(&io_a_eliminar->mutex);

    if (io_a_eliminar->proceso_actual != NULL) {
        log_warning(kernel_log_debug, "Proceso %d a EXIT por desconexión de IO: %s (ID: %d) (estaba en uso)",
                   io_a_eliminar->proceso_actual->pid, io_a_eliminar->nombre, io_a_eliminar->id_dispositivo);
        finalizar_proceso(io_a_eliminar->proceso_actual);
        io_a_eliminar->proceso_actual = NULL;
    }

    bool hay_otras_disponibles = false;
    pthread_mutex_lock(&mutex_dispositivos_io); 
    for (int i = 0; i < list_size(dispositivos_io); i++) {
        t_dispositivo_io* otra_io = list_get(dispositivos_io, i);
        if (otra_io != io_a_eliminar && strcmp(otra_io->nombre, io_a_eliminar->nombre) == 0) {
            hay_otras_disponibles = true;
            break;
        }
    }
    pthread_mutex_unlock(&mutex_dispositivos_io); 

    while (!squeue_is_empty(io_a_eliminar->cola_bloqueados)) {
        t_bloqueado_io* bloqueado = squeue_pop(io_a_eliminar->cola_bloqueados);

        if (hay_otras_disponibles) {
            t_dispositivo_io* nueva_io = buscar_dispositivo_io(io_a_eliminar->nombre, io_a_eliminar);
            if (nueva_io) {
                log_info(kernel_log, "Proceso %d de la cola de %s reasignado a otra IO disponible (ID: %d)", bloqueado->pcb->pid, io_a_eliminar->nombre, nueva_io->id_dispositivo);
                
                pthread_mutex_lock(&nueva_io->mutex);
                log_info(kernel_log_debug, "hola");
                if (nueva_io->ocupado) {
                    squeue_push(nueva_io->cola_bloqueados, bloqueado);
                    log_debug(kernel_log, "PID %d en cola de %s (ID: %d)", bloqueado->pcb->pid, nueva_io->nombre, nueva_io->id_dispositivo);
                } else {
                    nueva_io->ocupado = true;
                    nueva_io->proceso_actual = bloqueado->pcb;
                    log_info(kernel_log, "## (%d) - Bloqueado por IO: %s", bloqueado->pcb->pid, nueva_io->nombre);
                    enviar_pedido_a_io(nueva_io, bloqueado->pcb->pid, bloqueado->duracion_io);
                    log_debug(kernel_log, "PID %d enviado directamente a IO %s (ID: %d)", bloqueado->pcb->pid, nueva_io->nombre, nueva_io->id_dispositivo);
                    free(bloqueado); 
                }
                
                pthread_mutex_unlock(&nueva_io->mutex);

            } else {
                log_warning(kernel_log, "Proceso %d a EXIT: IO %s desconectada y no se encontró otra disponible para reasignar",
                           bloqueado->pcb->pid, io_a_eliminar->nombre);
                finalizar_proceso(bloqueado->pcb);
                free(bloqueado);
            }
        } else {
            log_warning(kernel_log, "Proceso %d a EXIT: IO %s desconectada y no hay otras instancias disponibles",
                       bloqueado->pcb->pid, io_a_eliminar->nombre);
            finalizar_proceso(bloqueado->pcb);
            free(bloqueado);
        }
    }
    
    pthread_mutex_lock(&mutex_dispositivos_io);
    list_remove(dispositivos_io, idx);
    pthread_mutex_unlock(&mutex_dispositivos_io);

    pthread_mutex_unlock(&io_a_eliminar->mutex); 
    pthread_mutex_destroy(&io_a_eliminar->mutex);
    squeue_destroy(io_a_eliminar->cola_bloqueados);
    free(io_a_eliminar->nombre);
    free(io_a_eliminar);
}*/

t_list* dispositivos_io;
pthread_mutex_t mutex_dispositivos_io;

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

    // se crea dispositivo IO y se agrega a la lista global
    t_dispositivo_io* nuevo = malloc(sizeof(t_dispositivo_io));
    nuevo->nombre = strdup(nombre_io);
    nuevo->fd = fd_io;
    nuevo->ocupado = false;
    pthread_mutex_init(&nuevo->mutex, NULL);

    // le puse un id para que sean mas faciles los logs
    pthread_mutex_lock(&mutex_proximo_id_io);
    nuevo->id_dispositivo = proximo_id_io++;
    pthread_mutex_unlock(&mutex_proximo_id_io);

    pthread_mutex_lock(&mutex_dispositivos_io);
    list_add(dispositivos_io, nuevo);
    pthread_mutex_unlock(&mutex_dispositivos_io);

    log_warning(kernel_log_debug, "Se conectó IO: %s (ID: %d)", nombre_io, nuevo->id_dispositivo);
    
    free(nombre_io);

    despachar_procesos_a_io(nuevo);

    while(1) {

        t_paquete* fin = recibir_paquete(fd_io);
        if (fin == NULL) {
            log_error(kernel_log_debug, "Desconexión de IO: %s (ID: %d)", nuevo->nombre, nuevo->id_dispositivo);
            eliminar_dispositivo_io_por_fd(fd_io);
            break;
        }

        switch (fin->codigo_operacion) {
        case FIN_IO:
            char* nombre = extraer_string_buffer(fin->buffer);
            uint32_t pid = extraer_uint32_buffer(fin->buffer);
            log_warning(kernel_log_debug, "llego paquete fin io, pid: %d, (ID: %d)", pid, nuevo->id_dispositivo);
            manejar_fin_io(nuevo); // Liberamos y atiendemos a los proximos
            free(nombre);
            destruir_paquete(fin);
            break;
        
        default:  
            log_error(kernel_log, "Paquete desconocido de IO: %s, codigo: %d", nuevo->nombre, fin->codigo_operacion);
            destruir_paquete(fin);
            break;
        }
    }

    close(fd_io);
    return NULL;
}

void manejar_fin_io(t_dispositivo_io* io_que_finalizo) {
    // recibo la instancia específica del dispositivo, para no tener que buscarla
    t_dispositivo_io* io = io_que_finalizo;

    if (!io) { 
        log_error(kernel_log, "Dispositivo IO NULL en manejar_fin_io");
        return;
    }

    pthread_mutex_lock(&io->mutex);

    // desbloquear el proceso que terminó la IO
    if (io->proceso_actual != NULL) {
        t_pcb* pcb = io->proceso_actual;

        //remover_de_cola_por_pid(cola_blocked, pcb->pid);

        pthread_mutex_lock(&pcb->mutex);
        if (pcb->estado_actual == SUSP_BLOCKED) {
            pthread_mutex_unlock(&pcb->mutex);
            remover_de_cola_por_pid(cola_susp_blocked, pcb->pid);
            pcb_cambio_estado(pcb, SUSP_READY);
            squeue_push(cola_susp_ready, pcb);
            sem_post(&sem_espacio_memoria);
            sem_post(&sem_nuevo_proceso);
        } else {
            pthread_mutex_unlock(&pcb->mutex);
            remover_de_cola_por_pid(cola_blocked, pcb->pid);
            log_info(kernel_log, "## (%d) Finalizó IO y pasa a READY", pcb->pid);
            pcb_cambio_estado(pcb, READY);
            squeue_push(cola_ready, pcb);

            for(int a = 0; a < squeue_size(cola_ready); a++) {
                t_pcb* aa = squeue_get(cola_ready, a);
                log_debug(kernel_log_debug, "Pids en COLA_READY: %d | EI: %f", aa->pid, aa->estimacion_rafaga);
            }

            evaluar_desalojo_srt(pcb);
            sem_post(&sem_procesos_en_ready);
        }

        io->proceso_actual = NULL;

    }

    // atender el siguiente proceso en la cola global, solo si existe

    if (!squeue_is_empty(cola_global_bloqueados)) {
        t_bloqueado_io* siguiente = (t_bloqueado_io*) squeue_pop(cola_global_bloqueados);
        enviar_pedido_a_io(io, siguiente->pcb->pid, siguiente->duracion_io);
        io->proceso_actual = siguiente->pcb;
        io->ocupado = true;
        log_info(kernel_log, "## (%d) - Bloqueado por IO: %s", siguiente->pcb->pid, io->nombre);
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

void eliminar_dispositivo_io_por_fd(int fd) {
    pthread_mutex_lock(&mutex_dispositivos_io);

    int idx = -1;
    t_dispositivo_io* io_a_eliminar = NULL;

    for (int i = 0; i < list_size(dispositivos_io); i++) {
        t_dispositivo_io* io = list_get(dispositivos_io, i);
        if (io->fd == fd) {
            idx = i;
            io_a_eliminar = io;
            break;
        }
    }

    if (idx != -1) {
        list_remove(dispositivos_io, idx);

        if (io_a_eliminar) { 
            bool hay_mas_dispositivos = list_size(dispositivos_io) > 0;

            pthread_mutex_lock(&io_a_eliminar->mutex); 
            
            // termino el proceso actual en ejecucion
            if (io_a_eliminar->proceso_actual != NULL) {
                log_warning(kernel_log_debug, "Proceso %d a EXIT por desconexión IO: %s, (ID: %d)", 
                           io_a_eliminar->proceso_actual->pid, io_a_eliminar->nombre, io_a_eliminar->id_dispositivo);
                finalizar_proceso(io_a_eliminar->proceso_actual);
            }
            
            if (hay_mas_dispositivos) {
                log_debug(kernel_log_debug, "Se desconectó IO %s (ID: %d), pero hay otros dispositivos disponibles.", io_a_eliminar->nombre, io_a_eliminar->id_dispositivo);
            } else {
                // si no quedan mas ios mandar a exit los procesos de la cola global de bloqueados
                while(!squeue_is_empty(cola_global_bloqueados)) {
                    t_bloqueado_io* bloqueado = squeue_pop(cola_global_bloqueados);
                    log_warning(kernel_log, "Proceso %d a EXIT por desconexión IO: %s (ID: %d)", bloqueado->pcb->pid, io_a_eliminar->nombre, io_a_eliminar->id_dispositivo);
                    finalizar_proceso(bloqueado->pcb);
                    free(bloqueado);
                }
            }
            
            pthread_mutex_unlock(&io_a_eliminar->mutex); 
            pthread_mutex_destroy(&io_a_eliminar->mutex);
            free(io_a_eliminar->nombre);
            free(io_a_eliminar);
        }
    }
    pthread_mutex_unlock(&mutex_dispositivos_io);
}

t_dispositivo_io* buscar_dispositivo_io(char* nombre) {
    t_dispositivo_io* encontrado = NULL;
    pthread_mutex_lock(&mutex_dispositivos_io);
    for (int i = 0; i < list_size(dispositivos_io); i++) {
        t_dispositivo_io* io = list_get(dispositivos_io, i);
        if (strcmp(io->nombre, nombre) == 0) {
            if(!io->ocupado) {
                encontrado = io;
                break;
            }
        }
    }
    pthread_mutex_unlock(&mutex_dispositivos_io);
    return encontrado;
}

void enviar_pedido_a_io(t_dispositivo_io* io, int pid, int duracion) {
    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pid);
    cargar_int_buffer(buffer, duracion);
    t_paquete* paquete = crear_paquete(PAQUETE, buffer);
    enviar_paquete(paquete, io->fd);
    destruir_paquete(paquete);
    io->ocupado = true;
}

void despachar_procesos_a_io(t_dispositivo_io* io) {
    pthread_mutex_lock(&io->mutex);

    if (io->ocupado) {
        pthread_mutex_unlock(&io->mutex);
        return;
    }

    for (int i = 0; i < squeue_size(cola_global_bloqueados); i++) {
        t_bloqueado_io* bloqueado = (t_bloqueado_io*) squeue_get(cola_global_bloqueados, i);
        
        if (strcmp(io->nombre, bloqueado->dispositivo_io) == 0) {
            t_bloqueado_io* proceso_a_despachar = (t_bloqueado_io*) squeue_remove_at(cola_global_bloqueados, i);

            io->ocupado = true;
            io->proceso_actual = proceso_a_despachar->pcb;

            log_info(kernel_log, "## (%d) - Bloqueado por IO: %s", proceso_a_despachar->pcb->pid, io->nombre);
            enviar_pedido_a_io(io, proceso_a_despachar->pcb->pid, proceso_a_despachar->duracion_io);
            log_debug(kernel_log_debug, "Proceso %d enviado a IO %s (ID: %d) desde la cola global", proceso_a_despachar->pcb->pid, io->nombre, io->id_dispositivo);
            
            free(proceso_a_despachar->dispositivo_io);
            free(proceso_a_despachar);
            
            pthread_mutex_unlock(&io->mutex);
            return;
        }
    }

    pthread_mutex_unlock(&io->mutex);
    
    log_debug(kernel_log_debug, "IO %s (ID: %d) se conectó, pero no se encontraron procesos en la cola global que lo necesiten.", io->nombre, io->id_dispositivo);
}