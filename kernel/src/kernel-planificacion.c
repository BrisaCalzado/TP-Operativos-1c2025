#include <kernel-planificacion.h>
#include <kernel-io.h>

void *planificador_largo_plazo(void* arg) {
    char* algoritmo = (char*)arg;

    // Esperar Enter para comenzar (estado STOP)
    printf("Presioná Enter para iniciar la planificación de largo plazo...\n");
    getchar();
    printf("Planificador de largo plazo iniciado.\n");

    while (1) {
        log_info(kernel_log, "Buscando procesos en NEW");
        sem_wait(&sem_nuevo_proceso); // // Espera hasta que haya un proceso en NEW
        sem_wait(&sem_espacio_memoria); // OJO SI PONGO ESTE SEMAFORO NO AVANZA EN LA CONSOLA
        //VER SI ESTA BIEN PONER LOS 2 SEMAFOROS (EN ESPECIAL VER SI ESTA BIEN EL 2DO SEMAFORO)
        // SUPONGO Q SI VA EL 2DO SEM XQ EN MEDIANO PLAZO HAGO EL POST DE ESTE --> LEER ULTIMO RENGLOS DEL PRIMER PARRAFO DE PLANIFICADOR MEDIANO PLAZO
        log_info(kernel_log, "Despertado: hay un proceso en NEW.");

        // Prioridad 1: Reintentar SUSP_READY antes que NEW
        if (!squeue_is_empty(cola_susp_ready)) {
            t_pcb* pcb = squeue_peek(cola_susp_ready);
            if (solicitar_inicio_a_memoria(pcb->pid, pcb->tamanio_proceso)) {
                pcb = squeue_pop(cola_susp_ready);
                pcb_cambio_estado(pcb, READY);
                squeue_push(cola_ready, pcb);
                evaluar_desalojo_srt(pcb);
                sem_post(&sem_procesos_en_ready);
                continue; // Volver a verificar SUSP_READY --> lo pusimos para priorizar reintentar procesos de cola_susp_ready antes que mirar cola_new --> para que no vaya directo al if de la cola de new
            }
        }

        // Prioridad 2: Procesar NEW según algoritmo
        if (!squeue_is_empty(cola_new) && squeue_is_empty(cola_susp_ready)) {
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
    log_info(kernel_log, "Algoritmo de largo plazo: FIFO");

    t_pcb* pcb = squeue_peek(cola_new);
    log_info(kernel_log, "Intentando inicializar proceso PID: %d (tamaño: %u)", pcb->pid, pcb->tamanio_proceso);
    
    if (solicitar_inicio_a_memoria(pcb->pid, pcb->tamanio_proceso)) {
        pcb = squeue_pop(cola_new);
        pcb_cambio_estado(pcb, READY);
        squeue_push(cola_ready, pcb);
        log_info(kernel_log, "Proceso PID %d encola en READY", pcb->pid);
        evaluar_desalojo_srt(pcb);
        sem_post(&sem_procesos_en_ready);
    } 
    else {
        log_info(kernel_log, "No hay espacio para PID %d. Esperando liberación...", pcb->pid);
        //sem_wait(&sem_espacio_memoria); // NO SE SI ESTA BIEN ESTO ACA O SI DEBERIA SER UN BREAK
        // decidi por ahora dejarlo sin semaforo, es decir salimos y esperamos nueva notificacion
    }
}

void manejar_pmcp() {
    log_info(kernel_log, "Algoritmo de largo plazo: PMCP");
    
    // Crear lista temporal ordenada por tamaño
    t_list* procesos_ordenados = list_create();
    int count = squeue_size(cola_new);
    
    // Copiar todos los procesos a la lista temporal
    for (int i = 0; i < count; i++) {
        list_add(procesos_ordenados, squeue_get(cola_new, i));
    }
    
    // Ordenar por tamaño ascendente
    list_sort(procesos_ordenados, (void*)comparar_tamanio_procesos);
    
    // Intentar ingresar todos los posibles en orden
    bool espacio_disponible = true;
    while (espacio_disponible && !list_is_empty(procesos_ordenados)) {
        t_pcb* mas_pequeno = list_remove(procesos_ordenados, 0);
        
        if (solicitar_inicio_a_memoria(mas_pequeno->pid, mas_pequeno->tamanio_proceso)) {
            remover_de_cola_new_por_pid(mas_pequeno->pid);
            pcb_cambio_estado(mas_pequeno, READY);
            squeue_push(cola_ready, mas_pequeno);
            log_info(kernel_log, "Proceso PID %d (tamaño %u) encola en READY", mas_pequeno->pid, mas_pequeno->tamanio_proceso);
            evaluar_desalojo_srt(mas_pequeno);
            sem_post(&sem_procesos_en_ready);
        } else {
            espacio_disponible = false;
            log_info(kernel_log, "No hay espacio para PID %d. Esperando liberación...", mas_pequeno->pid); 
            // Devolver a la lista para futuros intentos
            list_add(procesos_ordenados, mas_pequeno);
        }
    }
    
    list_destroy(procesos_ordenados);
}

int comparar_tamanio_procesos(t_pcb* a, t_pcb* b) {
    if (a->tamanio_proceso < b->tamanio_proceso) return -1;
    if (a->tamanio_proceso > b->tamanio_proceso) return 1;
    return 0;
}

void remover_de_cola_new_por_pid(uint32_t pid) {
    pthread_mutex_lock(cola_new->mutex);

    for (int i = 0; i < list_size(cola_new->cola->elements); i++) {
        t_pcb* pcb = list_get(cola_new->cola->elements, i);
        if (pcb->pid == pid) {
            list_remove(cola_new->cola->elements, i);
            // destruir_pcb(pcb); // FIJARME SI TENGO QUE DESTRUIR ACA EL PCB
            break;
        }
    }

    pthread_mutex_unlock(cola_new->mutex);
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
    if (respuesta->codigo_operacion != RESPUESTA_INICIO_PROCESO) {
    log_error(kernel_log, "Código inesperado de Memoria: %d", respuesta->codigo_operacion);
    }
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
    sem_post(&sem_nuevo_proceso);
    // revisar si esta bien que esten los 2 semaforos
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

//-- funciones auxiliares nuevas--
/*
void registrar_nueva_cpu(int fd_dispatch, int fd_interrupt, uint32_t id_cpu) {
    t_cpu* cpu = malloc(sizeof(t_cpu));
    cpu->id_cpu = id_cpu;
    cpu->fd_dispatch = fd_dispatch;
    cpu->fd_interrupt = fd_interrupt;
    cpu->proceso_actual = NULL;
    pthread_mutex_init(&cpu->mutex, NULL);
    
    pthread_mutex_lock(&mutex_cpus);
    list_add(cpus_conectadas, cpu);
    pthread_mutex_unlock(&mutex_cpus);
    
    log_info(kernel_log, "CPU %d registrada (Dispatch FD: %d, Interrupt FD: %d)", id_cpu, fd_dispatch, fd_interrupt);
}
*/
//-- funciones auxiliares nuevas--


// ver si le tengo que pasar las variabe¿les con lainfo del archivo de pseudocodigo como parametros !!!!
void *planificador_corto_plazo() {
    log_info(kernel_log, "Planificador de corto plazo iniciado - Algoritmo: %s", ALGORITMO_CORTO_PLAZO);

    // Inicialización de estructuras
    cpus_conectadas = list_create();
    pthread_mutex_init(&mutex_cpus, NULL);

    while (1) {
        sem_wait(&sem_procesos_en_ready);  // Espera bloqueante hasta que haya procesos
        
        // 1. Seleccionar próximo proceso según algoritmo
        t_pcb* pcb = NULL;

        if (strcmp(ALGORITMO_CORTO_PLAZO, "FIFO") == 0) {
            pcb = squeue_peek(cola_ready);
            squeue_pop(cola_ready);
        }
        else if (strcmp(ALGORITMO_CORTO_PLAZO, "SJF") == 0) {
            pcb = obtener_proceso_sjf(cola_ready);
        }
        else if (strcmp(ALGORITMO_CORTO_PLAZO, "SRT") == 0) {
            pcb = obtener_proceso_srt(cola_ready);
        } else {
            log_error(kernel_log, "Algoritmo de planificación no reconocido: %s", ALGORITMO_CORTO_PLAZO);
            continue;
        }

        if (pcb == NULL) {
            log_warning(kernel_log, "No hay procesos en READY");
            continue;
        }
        
        // 2. Cambiar estado del proceso
        pcb_cambio_estado(pcb, EXEC);
        log_info(kernel_log, "## (%d) - Proceso seleccionado para ejecución", pcb->pid);

        // 3. Obtener CPU libre
        t_cpu* cpu_libre = obtener_cpu_libre();
        if (cpu_libre == NULL) {
            log_warning(kernel_log, "No hay CPUs disponibles, reencolando PID %d", pcb->pid);
            pcb_cambio_estado(pcb, READY);
            squeue_push(cola_ready, pcb);
            sem_post(&sem_procesos_en_ready);
            continue;
        }

        // 4. Asignar proceso a CPU
        tiempo_ejecucion_actual = 0;  // Resetear contador // Para la rafaga
        
        enviar_proceso_a_cpu(pcb, cpu_libre);
            
        // 5. Manejar respuesta de CPU (en un hilo separado por CPU)
        pthread_t hilo_respuesta;
        t_args_respuesta* args = malloc(sizeof(t_args_respuesta));
        args->pcb = pcb;
        args->cpu = cpu_libre;
        pthread_create(&hilo_respuesta, NULL, manejar_respuesta_cpu, args);
        pthread_detach(hilo_respuesta);
    }
    return NULL;
}

t_pcb* obtener_proceso_sjf(t_squeue* cola_ready) { // elegimos proceso con menor estimacion_rafaga (variable que esta en el pcb)
    if (squeue_is_empty(cola_ready)) {
        return NULL;
    }
    
    // Buscar el proceso con la ráfaga estimada más corta
    t_pcb* proceso_seleccionado = NULL;
    double menor_estimacion = -1;
    int indice_seleccionado = -1; // me guardo el indce para no tener que recorrer de nuevo la cola para eleminar el proceso 
    
    pthread_mutex_lock(cola_ready->mutex);
    for (int i = 0; i < queue_size(cola_ready->cola); i++) {
        t_pcb* pcb = list_get(cola_ready->cola->elements, i);  // list_get no me saca el elemento de mi cola_ready. El element esta dentro del t_queue
        if (proceso_seleccionado == NULL || pcb->estimacion_rafaga < menor_estimacion) {
            proceso_seleccionado = pcb;
            menor_estimacion = pcb->estimacion_rafaga;
            indice_seleccionado = i;
        }
    }

    // Eliminar el proceso seleccionado de la cola_ready (si se encontro)
    if (indice_seleccionado != -1) {
        list_remove(cola_ready->cola->elements, indice_seleccionado);
    }

    pthread_mutex_unlock(cola_ready->mutex);

    return proceso_seleccionado;
}

t_pcb* obtener_proceso_srt(t_squeue* cola_ready) {
    if (squeue_is_empty(cola_ready)) {
        return NULL;
    }

    t_pcb* proceso_seleccionado = NULL;
    double menor_tiempo_restante = -1;
    int indice_seleccionado = -1;

    pthread_mutex_lock(cola_ready->mutex);
    
    // Buscar proceso con menor tiempo restante en ready
    for (int i = 0; i < queue_size(cola_ready->cola); i++) {
        t_pcb* pcb = list_get(cola_ready->cola->elements, i);
        double tiempo_restante = pcb->estimacion_rafaga - pcb->tiempo_ejecutado;
        
        // Asegurar que el tiempo restante no sea negativo
        if (tiempo_restante < 0) {
            tiempo_restante = 0;
        }

        if (proceso_seleccionado == NULL || tiempo_restante < menor_tiempo_restante) {
            proceso_seleccionado = pcb;
            menor_tiempo_restante = tiempo_restante;
            indice_seleccionado = i;
        }
    }

    // Remover el seleccionado de ready (si existe)
    if (indice_seleccionado != -1) {
        list_remove(cola_ready->cola->elements, indice_seleccionado);
    }
    
    pthread_mutex_unlock(cola_ready->mutex);

    return proceso_seleccionado;
}

t_cpu* obtener_cpu_libre() {
    t_cpu* cpu_libre = NULL;
    
    pthread_mutex_lock(&mutex_cpus);
    for (int i = 0; i < list_size(cpus_conectadas); i++) {
        t_cpu* cpu = list_get(cpus_conectadas, i);
        pthread_mutex_lock(&cpu->mutex);
        if (cpu->proceso_actual == NULL) {
            cpu_libre = cpu;
            pthread_mutex_unlock(&cpu->mutex);
            break;
        }
        pthread_mutex_unlock(&cpu->mutex);
    }
    pthread_mutex_unlock(&mutex_cpus);
    
    return cpu_libre;
}

void enviar_proceso_a_cpu(t_pcb* pcb, t_cpu* cpu) {
    log_info(kernel_log, "Enviando proceso PID %d a CPU %d (PC: %d)", 
             pcb->pid, cpu->id_cpu, pcb->program_counter);
    
    // Bloquear CPU para actualizar su estado
    pthread_mutex_lock(&cpu->mutex);
    cpu->proceso_actual = pcb;
    pthread_mutex_unlock(&cpu->mutex);
    
    // Enviar por el socket específico de esta CPU
    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pcb->pid);
    cargar_uint32_buffer(buffer, pcb->program_counter);
    
    t_paquete* paquete = crear_paquete(DISPATCH_PROCESO, buffer);
    enviar_paquete(paquete, cpu->fd_dispatch);
    destruir_paquete(paquete);
}

void* manejar_respuesta_cpu(void* args) {
    t_args_respuesta* parametros = (t_args_respuesta*)args;
    t_pcb* pcb = parametros->pcb;
    t_cpu* cpu = parametros->cpu;
    
    // 1. Recibir respuesta de la CPU específica
    t_respuesta_cpu respuesta;
    t_paquete* paquete = recibir_paquete(cpu->fd_dispatch);
    
    if (paquete == NULL || paquete->codigo_operacion != RESPUESTA_DISPATCH) {
        log_error(kernel_log, "Error en respuesta de CPU %d", cpu->id_cpu);
        respuesta.motivo = ERROR_PROCESO;
    }
    
    respuesta.pid = extraer_uint32_buffer(paquete->buffer);
    respuesta.pc_actualizado = extraer_uint32_buffer(paquete->buffer);
    respuesta.motivo = extraer_uint32_buffer(paquete->buffer);
    respuesta.rafaga_ejecutada = extraer_uint32_buffer(paquete->buffer);
    //respuesta.archivo = extraer_uint32_buffer(paquete->buffer);
    respuesta.archivo = extraer_string_buffer(paquete->buffer);//no se si usa char*
    respuesta.tamanio = extraer_uint32_buffer(paquete->buffer);
    //respuesta.dispositivo = extraer_uint32_buffer(paquete->buffer);
    respuesta.dispositivo = extraer_string_buffer(paquete->buffer);
    respuesta.tiempo = extraer_uint32_buffer(paquete->buffer);
    
    if (paquete != NULL) {
        destruir_paquete(paquete);
    }
    
    // 2. Procesar la respuesta
    procesar_respuesta_cpu(pcb, respuesta, cpu);
    
    // 3. Liberar CPU
    pthread_mutex_lock(&cpu->mutex);
    cpu->proceso_actual = NULL;
    pthread_mutex_unlock(&cpu->mutex);
    
    free(parametros);
    return NULL;
    
}

void procesar_respuesta_cpu(t_pcb* pcb, t_respuesta_cpu respuesta, t_cpu* cpu) {
    // Verificar que el PID coincida
    if (pcb->pid != respuesta.pid) {
        log_error(kernel_log, "Error: PID de respuesta no coincide (%d != %d)",  pcb->pid, respuesta.pid);
        return;
    }
    
    // Actualización de estado
    pcb->program_counter = respuesta.pc_actualizado;
    tiempo_ejecucion_actual = respuesta.rafaga_ejecutada;
    pcb->tiempo_ejecutado += respuesta.rafaga_ejecutada;
    
    // Manejar según el motivo de devolución
    switch (respuesta.motivo) {
        case FIN_INSTRUCCION:
            log_info(kernel_log, "## (%d) - Proceso devuelto por FIN_INSTRUCCION", pcb->pid);
            actualizar_estimacion_rafaga(pcb);
            
            if (strcmp(ALGORITMO_CORTO_PLAZO, "SRT") == 0) {
                //hay que replanificar
                pcb_cambio_estado(pcb, READY);
                squeue_push(cola_ready, pcb); 
                
                // Obtener el proceso más adecuado (puede ser el mismo)
                t_pcb* proximo = obtener_proceso_srt(cola_ready);
                if (proximo != NULL) {
                    pcb_cambio_estado(proximo, EXEC);
                    
                    if(proximo != pcb) {
                        log_info(kernel_log, "## (%d) - Desalojado en CPU %d por SRT", pcb->pid, cpu->id_cpu);
                    }
                    
                    enviar_proceso_a_cpu(proximo, cpu); //Usamos misma cpu
                }
            } else {
                enviar_proceso_a_cpu(pcb, cpu); // al no replanificar mando el mismo
            }
            break;
            
        case INTERRUPCION_IO:
            log_info(kernel_log, "## (%d) - Proceso devuelto por INTERRUPCION_IO", pcb->pid);
            //pcb_cambio_estado(pcb, BLOCKED); //tambièn lo hacen adentro?
            syscall_io(pcb, respuesta.dispositivo, respuesta.tiempo);
            // Aquí deberías agregarlo a la cola de I/O correspondiente
            free(respuesta.dispositivo);
            break;
            
        case FIN_PROCESO: //serìa exit??
            log_info(kernel_log, "## (%d) - Proceso devuelto por FIN_PROCESO", pcb->pid);
            finalizar_proceso(pcb);
            break;

        case SYS_DUMP_MEMORY:
            log_info(kernel_log, "## (%d) - Proceso devuelto por DUMP_MEMORY", pcb->pid);
            //pcb_cambio_estado(pcb, BLOCKED); 
            //agregar_a_dump_blocked(pcb); //supongo que no hay lista de bloqueados por dump
            syscall_dump_memory(pcb);
            //solicitar_dump_a_memoria(pcb->pid);//solicitar dump a Memoria (PID del proceso que pidió dump)
            break;
        case SYS_INIT_PROC:
            log_info(kernel_log, "## (%d) - Proceso devuelto por INIT_PROC", pcb->pid);
            syscall_init_proc(respuesta.archivo, respuesta.tamanio);
            free(respuesta.archivo);
            break;
        case INTERRUPCION_SRT:
            log_info(kernel_log, "## (%d) - Proceso devuelto por INTERRUPCION_SRT", pcb->pid);
            pcb_cambio_estado(pcb, READY);
            squeue_push(cola_ready, pcb);
            evaluar_desalojo_srt(pcb);
            sem_post(&sem_procesos_en_ready);
            break;
            
        default:
            log_info(kernel_log, "## (%d) - Motivo de devolución desconocido: %d", pcb->pid, respuesta.motivo);
            pcb_cambio_estado(pcb, READY);
            squeue_push(cola_ready, pcb);
            evaluar_desalojo_srt(pcb);
            sem_post(&sem_procesos_en_ready);
            break;
    }
}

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
    sem_post(&sem_nuevo_proceso);
}
void syscall_io(t_pcb* pcb, char* dispositivo, uint32_t tiempo) {
    log_info(kernel_log, "## (%d) - Bloqueado por IO: %s", pcb->pid, dispositivo);
    
    // 1. Buscar dispositivo IO
    t_dispositivo_io* disp = buscar_dispositivo_io(dispositivo);//valido dispositivo sino finalizar proceso
    if (disp == NULL) {
        log_error(kernel_log, "Dispositivo %s no encontrado", dispositivo);
        pcb_cambio_estado(pcb, EXIT);
        return;
    }

    // 2. Cambiar estado a BLOCKED
    pcb_cambio_estado(pcb, BLOCKED);

    // 3. Estructura para bloquear el proceso
    t_bloqueado_io* bloqueado = malloc(sizeof(t_bloqueado_io));
    bloqueado->pcb = pcb;
    bloqueado->duracion_io = tiempo;
        
    // 4. Manejar cola de IO //Si está ocupado, el proceso se encola.
    //Si está libre, se envía inmediatamente el pedido al módulo IO.
    pthread_mutex_lock(&disp->mutex);
    if (disp->ocupado) {
        squeue_push(disp->cola_bloqueados, bloqueado); //var compartida
        log_info(kernel_log, "PID %d en cola de %s", pcb->pid, dispositivo);
    } else {
        disp->ocupado = true; //var compartida
        disp->proceso_actual = pcb; //var compartida
        enviar_pedido_a_io(disp, pcb->pid, tiempo);
        log_info(kernel_log, "PID %d enviado directamente a IO %s", pcb->pid, dispositivo);
    }
    pthread_mutex_unlock(&disp->mutex);
}


void evaluar_desalojo_srt(t_pcb* pcb_nuevo) {
    if (strcmp(ALGORITMO_CORTO_PLAZO, "SRT") != 0) {
        return;
    }

    double tiempo_restante_nuevo = pcb_nuevo->estimacion_rafaga - pcb_nuevo->tiempo_ejecutado;
    if (tiempo_restante_nuevo < 0) tiempo_restante_nuevo = 0;

    pthread_mutex_lock(&mutex_cpus);
    
    // Buscar el proceso en ejecución con mayor tiempo restante que sea mayor al nuevo
    t_cpu* cpu_a_desalojar = NULL;
    double mayor_diferencia = -1;
    
    for (int i = 0; i < list_size(cpus_conectadas); i++) {
        t_cpu* cpu = list_get(cpus_conectadas, i);
        pthread_mutex_lock(&cpu->mutex);
        
        if (cpu->proceso_actual != NULL) {
            t_pcb* pcb_ejecutando = cpu->proceso_actual;
            double tiempo_restante_actual = pcb_ejecutando->estimacion_rafaga - pcb_ejecutando->tiempo_ejecutado;
            if (tiempo_restante_actual < 0) tiempo_restante_actual = 0;
            
            if (tiempo_restante_nuevo < tiempo_restante_actual) {
                double diferencia = tiempo_restante_actual - tiempo_restante_nuevo;
                if (diferencia > mayor_diferencia) {
                    mayor_diferencia = diferencia;
                    cpu_a_desalojar = cpu;
                }
            }
        }
        pthread_mutex_unlock(&cpu->mutex);
    }
    
    if (cpu_a_desalojar != NULL) {
        t_pcb* pcb_a_desalojar = cpu_a_desalojar->proceso_actual;
        log_info(kernel_log, "## %d - Desalojado por SRT a favor de PID %d", 
                pcb_a_desalojar->pid, pcb_nuevo->pid);

        // Desalojar el proceso
        enviar_interrupcion_cpu(pcb_a_desalojar->pid, cpu_a_desalojar->id_cpu);
        
        // Cambiar estado y reencolar
        pcb_cambio_estado(pcb_a_desalojar, READY);
        squeue_push(cola_ready, pcb_a_desalojar);
        
        sem_post(&sem_procesos_en_ready);
    }
    
    pthread_mutex_unlock(&mutex_cpus);
}

void actualizar_estimacion_rafaga(t_pcb* pcb) {
    double estimacion_anterior = pcb->estimacion_rafaga; // Est(n)
    double rafaga_real = tiempo_ejecucion_actual;  // R(n)

    // Fórmula: Est(n+1) = α * R(n) + (1 - α) * Est(n)

    double nueva_estimacion = ALFA * rafaga_real + (1 - ALFA) * estimacion_anterior;
    pcb->estimacion_rafaga = nueva_estimacion;
    pcb->tiempo_ejecutado = 0; // Reset para la próxima ráfaga

    log_debug(kernel_log_debug, "PID %d - Nueva estimación: %.2f (R: %.2f, α: %d)", pcb->pid, pcb->estimacion_rafaga, rafaga_real, ALFA);
}

void enviar_interrupcion_cpu(uint32_t pid, uint32_t id_cpu) {
    pthread_mutex_lock(&mutex_cpus);
    t_cpu* cpu = buscar_cpu_por_id(id_cpu);
    if (cpu) {
        log_info(kernel_log, "Enviando interrupción a CPU %d para PID %d", id_cpu, pid);
        
        t_buffer* buffer = crear_buffer();
        cargar_uint32_buffer(buffer, pid);
        t_paquete* paquete = crear_paquete(INTERRUPCION_CPU, buffer);
        enviar_paquete(paquete, cpu->fd_interrupt);
        destruir_paquete(paquete);
    }
    pthread_mutex_unlock(&mutex_cpus);
}

t_cpu* buscar_cpu_por_id(uint32_t id_cpu) {
    t_cpu* cpu_encontrada = NULL;
    
    for (int i = 0; i < list_size(cpus_conectadas); i++) {
        t_cpu* cpu = list_get(cpus_conectadas, i);
        if (cpu->id_cpu == id_cpu) {
            cpu_encontrada = cpu;
            break;
        }
    }
// no puse mutex entre el for porque creo que ya esta bloqueado una vez que esta funcion es llamada en enviar_interrupcion_cpu
    return cpu_encontrada;
}

// --------------- PLANIFICADOR MEDIANO PLAZO ----------------

void* planificador_mediano_plazo() {
    while(1) {
        // Esperar el tiempo configurado antes de suspender
        usleep(TIEMPO_SUSPENSION * 1000);
        
        // Revisar procesos en BLOCKED para suspender
        pthread_mutex_lock(cola_blocked->mutex);
        for (int i = 0; i < list_size(cola_blocked->cola->elements); i++) {
            t_pcb* pcb = list_get(cola_blocked->cola->elements, i);
            if (debe_suspender(pcb)) {
                suspender_proceso(pcb);
                list_remove(cola_blocked->cola->elements, i);
                i--; // Ajustar índice después de remover
            }
        }
        pthread_mutex_unlock(cola_blocked->mutex);
    }
    return NULL;
}
 // LO QUE HICE FUE QUE CADA TIEMPO_SUSPENSION REVISA TODO LOS PROCESOS BLOQUEADOS Y SE FIJA UNO POR UNO SI HAY QUE SUSPENDERLOS O NO. lO HICE ASI PORQUE ERA MAS FACIL DE IMPLEMENTAR
 // OTRA ALTERNATIVA: CADA VEZ QUE UN PROCESO SE BLOQUEA, CON UN SEMAFORO BINARIO LLAMA AL PLANIFICADR DE MEDIANO PLAZO Y ACA SE HACE UN HILO POR PROCESO BLOQUEADO PARA SUSPENDER Y DESUSPENDER

bool debe_suspender(t_pcb* pcb) {
    // Verificar si el proceso lleva más tiempo del configurado en BLOCKED
    clock_t ahora = clock();
    double tiempo_bloqueado = (double)(ahora - pcb->tiempo_inicio_bloqueo) / CLOCKS_PER_SEC * 1000;
    return tiempo_bloqueado > TIEMPO_SUSPENSION;
}

void suspender_proceso(t_pcb* pcb) {
    // 1. Cambiar estado a SUSP_BLOCKED
    pcb_cambio_estado(pcb, SUSP_BLOCKED);
    
    // 2. Enviar a SWAP (comunicación con Memoria)
    enviar_a_swap(pcb->pid);
    
    // 3. Mover a cola de SUSP_BLOCKED
    squeue_push(cola_susp_blocked, pcb);
    
    // 4. Intentar cargar nuevos procesos ahora que hay más memoria libre
    sem_post(&sem_espacio_memoria);
}

bool enviar_a_swap(uint32_t pid) {
    // EN COMPARACION CON LAS PRIMERA CONEXIONES A MEMORIA HICE POCAS VERIFICACIONES, TAL VEZ DEBA AGREGARLAS
    int socket_memoria = conectar_a_memoria();
    if (socket_memoria == -1) return false;

    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pid);  
    
    t_paquete* paquete = crear_paquete(SUSPENSION_PROCESO, buffer); // SI YA EXISITIA E CODE OP CAMBIARLO Y SACARLO DEL UTILS
    enviar_paquete(paquete, socket_memoria);
    destruir_paquete(paquete);
    
    // Esperar respuesta
    t_paquete* respuesta = recibir_paquete(socket_memoria);
    bool resultado = false;
    
    if (respuesta && respuesta->codigo_operacion == RESPUESTA_SUSPENSION) {  // SI YA EXISITIA E CODE OP CAMBIARLO Y SACARLO DEL UTILS
        resultado = extraer_int_buffer(respuesta->buffer);
    }
    
    if (respuesta) destruir_paquete(respuesta);
    desconectar_de_memoria(socket_memoria);
    
    return resultado;
}

// HICE TODO EL PRIMER PARRAFO DE PLANIFICADOR MEDIOANOO PLAZO