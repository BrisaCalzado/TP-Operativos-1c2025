#include <kernel-planificacion.h>
#include <kernel-io.h>

void *planificador_largo_plazo(void* arg) {
    char* algoritmo = (char*)arg;

    // Esperar Enter para comenzar (estado STOP)
    log_debug(kernel_log_debug, "Presioná Enter para iniciar la planificación de largo plazo...\n");
    getchar();
    log_debug(kernel_log_debug, "Planificador de largo plazo iniciado.\n");

    while (1) {
        log_debug(kernel_log_debug, "Buscando procesos en NEW");
        sem_wait(&sem_nuevo_proceso); // // Espera hasta que haya un proceso en NEW
        log_debug(kernel_log_debug, "paso sem nuevo proceso");
        sem_wait(&sem_espacio_memoria); 
        //VER SI ESTA BIEN PONER LOS 2 SEMAFOROS (EN ESPECIAL VER SI ESTA BIEN EL 2DO SEMAFORO)
        // SUPONGO Q SI VA EL 2DO SEM XQ EN MEDIANO PLAZO HAGO EL POST DE ESTE --> LEER ULTIMO RENGLOS DEL PRIMER PARRAFO DE PLANIFICADOR MEDIANO PLAZO
        log_debug(kernel_log_debug, "Despertado: hay un proceso en NEW.");

        // Prioridad 1: Reintentar SUSP_READY antes que NEW
        if (!squeue_is_empty(cola_susp_ready)) {
            t_pcb* pcb = squeue_peek(cola_susp_ready);
            if (desuspender_proceso(pcb->pid)) {
                pcb = squeue_pop(cola_susp_ready);
                pcb_cambio_estado(pcb, READY);
                squeue_push(cola_ready, pcb);

                for(int a = 0; a < squeue_size(cola_ready); a++) {
                    t_pcb* aa = squeue_get(cola_ready, a);
                    log_debug(kernel_log_debug, "Pids en COLA_READY: %d | EI: %f", aa->pid, aa->estimacion_rafaga);
                }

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
    log_debug(kernel_log_debug, "Algoritmo de largo plazo: FIFO");
    
    // Mientras la cola NEW no esté vacía
    while (!squeue_is_empty(cola_new)) { 
        t_pcb* pcb_actual = squeue_peek(cola_new); // <-- Obtener el PCB actual al inicio de CADA iteración
        log_debug(kernel_log_debug, "Intentando inicializar proceso PID: %d (tamaño: %u)", pcb_actual->pid, pcb_actual->tamanio_proceso);

        // Intentar solicitar inicio a Memoria para el PCB actual
        if (solicitar_inicio_a_memoria(pcb_actual->pid, pcb_actual->tamanio_proceso, pcb_actual->archivo_pseudocodigo)) {
            // Si Memoria lo acepta, entonces sí lo removemos de NEW y lo pasamos a READY
            t_pcb* pcb_procesado = squeue_pop(cola_new); // Se asume que pcb_procesado es el mismo que pcb_actual
            
            // Verificación opcional, pero buena práctica:
            if (pcb_procesado != pcb_actual) {
                log_error(kernel_log_debug, "Error lógico: PCB peeked no es el mismo que PCB popped!");
                // Manejar este caso si es un error crítico
            }

            pcb_cambio_estado(pcb_procesado, READY);
            squeue_push(cola_ready, pcb_procesado);
            log_debug(kernel_log_debug, "Proceso PID %d encola en READY", pcb_procesado->pid);

            for(int a = 0; a < squeue_size(cola_ready); a++) {
                t_pcb* aa = squeue_get(cola_ready, a);
                log_debug(kernel_log_debug, "Pids en COLA_READY: %d | EI: %f", aa->pid, aa->estimacion_rafaga);
            }

            evaluar_desalojo_srt(pcb_procesado);
            sem_post(&sem_procesos_en_ready);
        } 
        else {
            log_debug(kernel_log_debug, "No hay espacio para PID %d. Esperando liberación...", pcb_actual->pid);
            // Si no hay espacio para el proceso actual, salimos del bucle.
            // El planificador de largo plazo volverá a intentar en el siguiente ciclo
            // (cuando se postee sem_espacio_memoria o llegue un nuevo proceso).
            break; 
        }
    }
}


void manejar_pmcp() {
    log_debug(kernel_log_debug, "Algoritmo de largo plazo: PMCP");
    
    // Crear lista temporal ordenada por tamaño
    t_list* procesos_ordenados = list_create();
    int count = squeue_size(cola_new);
    
    // Copiar todos los procesos a la lista temporal
    for (int i = 0; i < count; i++) {
        list_add(procesos_ordenados, squeue_get(cola_new, i));
    }
    
    // Ordenar por tamaño
    list_sort(procesos_ordenados, ordenar_por_tamanio);  // ORDENA IN-PLACE

    for (int j = 0; j < count; j++) {
        t_pcb* pcb = list_get(procesos_ordenados, j);
        log_debug(kernel_log_debug, "LISTA ORDENADA - PID: %d, Tamaño: %u", pcb->pid, pcb->tamanio_proceso);
    }
    
    // Intentar ingresar todos los posibles en orden
    bool espacio_disponible = true;
    while (espacio_disponible && !list_is_empty(procesos_ordenados)) {
        t_pcb* mas_pequeno = list_remove(procesos_ordenados, 0);
        
        if (solicitar_inicio_a_memoria(mas_pequeno->pid, mas_pequeno->tamanio_proceso, mas_pequeno->archivo_pseudocodigo)) {
            remover_de_cola_por_pid(cola_new, mas_pequeno->pid);
            pcb_cambio_estado(mas_pequeno, READY);
            squeue_push(cola_ready, mas_pequeno);
            log_debug(kernel_log_debug, "Proceso PID %d (tamaño %u) encola en READY", mas_pequeno->pid, mas_pequeno->tamanio_proceso);

            for(int a = 0; a < squeue_size(cola_ready); a++) {
                t_pcb* aa = squeue_get(cola_ready, a);
                log_debug(kernel_log_debug, "Pids en COLA_READY: %d | EI: %f", aa->pid, aa->estimacion_rafaga);
            }

            evaluar_desalojo_srt(mas_pequeno);
            sem_post(&sem_procesos_en_ready);
        } else {
            espacio_disponible = false;
            log_debug(kernel_log_debug, "No hay espacio para PID %d. Esperando liberación...", mas_pequeno->pid); 
            // Devolver a la lista para futuros intentos
            list_add(procesos_ordenados, mas_pequeno);
        }
    }
    
    list_destroy(procesos_ordenados);
}

bool ordenar_por_tamanio(void* a, void* b) {
    t_pcb* pcb_a = (t_pcb*)a;
    t_pcb* pcb_b = (t_pcb*)b;

    return pcb_a->tamanio_proceso < pcb_b->tamanio_proceso;
}

void remover_de_cola_por_pid(t_squeue* cola, uint32_t pid) {
    pthread_mutex_lock(cola->mutex);

    for (int i = 0; i < list_size(cola->cola->elements); i++) {
        t_pcb* pcb = list_get(cola->cola->elements, i);
        if (pcb->pid == pid) {
            list_remove(cola->cola->elements, i);
            break;
        }
    }

    pthread_mutex_unlock(cola->mutex);
}

bool solicitar_inicio_a_memoria(uint32_t pid, uint32_t tamanio_proceso, char* archivo_pseudocodigo) {
    log_debug(kernel_log_debug, "[MEM] Intentando conectar con Memoria para PID: %d", pid);
    
    int socket_memoria = conectar_a_memoria();
    if (socket_memoria == -1) {
        log_error(kernel_log, "Error al conectar con Memoria para iniciar proceso PID: %d", pid);
        return false;
    }

    log_debug(kernel_log_debug, "[MEM] Conectado con Memoria. Enviando solicitud de inicio para PID: %d", pid);

    // Crear y enviar la solicitud de inicio de proceso
    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pid);             // PID del proceso
    cargar_uint32_buffer(buffer, tamanio_proceso); // Tamaño del proceso
    cargar_string_buffer(buffer, archivo_pseudocodigo);

    t_paquete* paquete = crear_paquete(INICIAR_PROCESO, buffer);
    enviar_paquete(paquete, socket_memoria);
    destruir_paquete(paquete);  

    log_debug(kernel_log_debug, "[MEM] Solicitud enviada. Esperando respuesta...");

    // Esperar respuesta de la memoria
    t_paquete* respuesta = recibir_paquete(socket_memoria);
    if (respuesta == NULL) {
        log_error(kernel_log, "Error al recibir respuesta de Memoria para PID: %d", pid);
        desconectar_de_memoria(socket_memoria);
        return false;
    }
    if (respuesta->codigo_operacion != RESPUESTA_INICIO_PROCESO) {
        log_error(kernel_log, "Código inesperado de Memoria: %d", respuesta->codigo_operacion);
    }
    
    log_debug(kernel_log_debug, "[MEM] Respuesta recibida. Código de operación: %d", respuesta->codigo_operacion);

    bool resultado = false;
    if (respuesta->codigo_operacion == RESPUESTA_INICIO_PROCESO) {
        resultado = extraer_int_buffer(respuesta->buffer);
        if (resultado) {
            log_debug(kernel_log_debug, "Memoria aceptó iniciar proceso PID: %d", pid);
        } else {
            log_debug(kernel_log_debug, "Memoria rechazó iniciar proceso PID: %d (sin espacio suficiente)", pid);
        }
    } else {
        log_error(kernel_log, "Respuesta inesperada de Memoria para PID: %d. Código: %d", 
                 pid, respuesta->codigo_operacion);
    }

    destruir_paquete(respuesta);
    desconectar_de_memoria(socket_memoria);
    return resultado;
}


void finalizar_proceso(t_pcb* pcb) {
    if (pcb == NULL) return;

    uint32_t pid = pcb->pid; // Guardar PID antes de liberar

    pcb_cambio_estado(pcb, EXIT);  

    enviar_finalizacion_a_memoria(pid);

    log_info(kernel_log, "## PID %d - Finaliza el proceso.", pid);
    
    mostrar_metricas_pcb(pcb);
    
    //Saco el proceso de la cola en la que estaba
    remover_de_cola_por_pid(cola_new, pid);
    remover_de_cola_por_pid(cola_ready, pid);
    remover_de_cola_por_pid(cola_blocked, pid);
    remover_de_cola_por_pid(cola_susp_ready, pid);
    remover_de_cola_por_pid(cola_susp_blocked, pid);
    remover_de_cola_por_pid(cola_global_de_pcb, pid);

    destruir_pcb(pcb);

    // 5. Notificar al planificador para reintentar cargar procesos
    sem_post(&sem_espacio_memoria);
    sem_post(&sem_nuevo_proceso);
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
            log_debug(kernel_log_debug, "Memoria %s la liberación de PID: %d", resultado ? "confirmó" : "rechazó", pid);
        }
        destruir_paquete(respuesta);
    }

    desconectar_de_memoria(socket_memoria);
}


// -------------------CORTO PLAZO

void *planificador_corto_plazo() {
    log_debug(kernel_log_debug, "Planificador de corto plazo iniciado - Algoritmo: %s", ALGORITMO_CORTO_PLAZO);

    // Inicialización de estructuras
    cpus_conectadas = list_create();
    pthread_mutex_init(&mutex_cpus, NULL);

    while (1) {
        sem_wait(&sem_procesos_en_ready);  // Espera bloqueante hasta que haya procesos
        sem_wait(&sem_cpu_libre);

        log_debug(kernel_log_debug, "Contenido de la cola READY:");
        for (int i = 0; i < squeue_size(cola_ready); i++) {
            t_pcb* pcb = squeue_get(cola_ready, i);
            log_debug(kernel_log_debug, "-> PID: %d | PC: %d | EI: %f", pcb->pid, pcb->program_counter, pcb->estimacion_rafaga);
        }

        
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
            pcb = obtener_proceso_sjf(cola_ready);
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
        log_debug(kernel_log_debug, "## (%d) - Proceso seleccionado para ejecución", pcb->pid);

        // 3. Obtener CPU libre
        //sem_wait(&sem_cpu_libre);
        //sem cpu libre y lo inicializo en 1  //> post cuando libero una cpu
        limpiar_cpus_desconectadas();
        log_debug(kernel_log_debug, "Checking for available CPUs...");

        t_cpu* cpu_libre = obtener_cpu_libre();
        if (cpu_libre == NULL) {
            log_warning(kernel_log, "No hay CPUs disponibles, reencolando PID %d", pcb->pid);
            pcb_cambio_estado(pcb, READY);
            squeue_push(cola_ready, pcb);
            sem_post(&sem_procesos_en_ready);
            continue;
        }

        // 4. Asignar proceso a CPU
        //tiempo_ejecucion_actual = 0;  // Resetear contador // Para la rafaga
        
        enviar_proceso_a_cpu(pcb, cpu_libre);

        if (strcmp(ALGORITMO_CORTO_PLAZO, "SRT") == 0) {
            pcb->tiempo_inicio_dispatch = get_current_time_milliseconds();
            pcb->estimacion_rafaga_al_dispatch = pcb->estimacion_rafaga;
        }
            
        // 5. Manejar respuesta de CPU (en un hilo separado por CPU)
        /*pthread_t hilo_respuesta;
        t_args_respuesta* args = malloc(sizeof(t_args_respuesta));
        args->pcb = pcb;
        args->cpu = cpu_libre;
        pthread_create(&hilo_respuesta, NULL, manejar_respuesta_cpu, args);
        pthread_detach(hilo_respuesta);*/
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
/*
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
}*/

t_cpu* obtener_cpu_libre() {
    t_cpu* cpu_libre = NULL;

    pthread_mutex_lock(&mutex_cpus);
    for(int h = 0; h < list_size(cpus_conectadas); h++) {
        t_cpu* cpu1 = list_get(cpus_conectadas, h);
        if(cpu1->proceso_actual == NULL) {
            log_debug(kernel_log_debug, "cpu libre: -> ID_CPU: %d", cpu1->id_cpu);
        }
    }
    pthread_mutex_unlock(&mutex_cpus);
    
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

bool cpu_esta_conectada(t_cpu* cpu) {
    // Verificar si los file descriptors siguen válidos
    if (fcntl(cpu->fd_dispatch, F_GETFL) == -1 || fcntl(cpu->fd_interrupt, F_GETFL) == -1) {
        return false;
    }
    return true;
}

void limpiar_cpus_desconectadas() {
    pthread_mutex_lock(&mutex_cpus);
    
    for (int i = list_size(cpus_conectadas) - 1; i >= 0; i--) {
        t_cpu* cpu = list_get(cpus_conectadas, i);
        if (!cpu_esta_conectada(cpu)) {
            list_remove(cpus_conectadas, i);
            free(cpu);
        }
    }
    
    pthread_mutex_unlock(&mutex_cpus);
}

void enviar_proceso_a_cpu(t_pcb* pcb, t_cpu* cpu) {
    log_debug(kernel_log_debug, "Enviando proceso PID %d a CPU %d (PC: %d) - (Total CPUs: %d)", 
             pcb->pid, cpu->id_cpu, pcb->program_counter, list_size(cpus_conectadas));
    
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

void* hilo_respuesta_por_cpu(void* args) {
    t_cpu* cpu = (t_cpu*)args;
    log_debug(kernel_log_debug, "Iniciado hilo de respuesta para CPU %d. Escuchando en el FD: %d", cpu->id_cpu, cpu->fd_dispatch);

    while (1) {
        // 1. Recibir respuesta de la CPU
        t_paquete* paquete = recibir_paquete(cpu->fd_dispatch);

        // Si el paquete es NULL, la CPU se ha desconectado o ha habido un error.
        if (paquete == NULL || paquete->codigo_operacion != RESPUESTA_DISPATCH) {
            log_error(kernel_log, "Error en la respuesta de CPU %d o desconexión abrupta. Terminando el hilo de respuesta.", cpu->id_cpu);
            if (paquete) {
                destruir_paquete(paquete);
            }
            // Eliminar la CPU de la lista global
            pthread_mutex_lock(&mutex_cpus);

            for (int i = 0; i < list_size(cpus_conectadas); i++) {
                t_cpu* c = list_get(cpus_conectadas, i);
                if (c->id_cpu == cpu->id_cpu) {
                    list_remove_and_destroy_element(cpus_conectadas, i, free);
                    break;
                }
            }

            pthread_mutex_unlock(&mutex_cpus);

            close(cpu->fd_dispatch);
            close(cpu->fd_interrupt);
            break; // Salir del bucle y terminar el hilo
        }

        // 2. Extraer los datos del buffer en la estructura de respuesta
        t_respuesta_cpu respuesta;
        respuesta.pid = extraer_uint32_buffer(paquete->buffer);
        respuesta.pc_actualizado = extraer_uint32_buffer(paquete->buffer);
        respuesta.motivo = extraer_uint32_buffer(paquete->buffer);
        respuesta.rafaga_ejecutada = extraer_uint32_buffer(paquete->buffer);
        respuesta.archivo = extraer_string_buffer(paquete->buffer);
        respuesta.tamanio = extraer_uint32_buffer(paquete->buffer);
        respuesta.dispositivo = extraer_string_buffer(paquete->buffer);
        respuesta.tiempo = extraer_uint32_buffer(paquete->buffer);

        log_debug(kernel_log_debug, "Recibida respuesta de CPU %d para PID %d. Motivo: %d", cpu->id_cpu, respuesta.pid, respuesta.motivo);

        // 3. Buscar el PCB correspondiente al PID
        t_pcb* pcb = buscar_pcb_por_pid(respuesta.pid);

        if (pcb == NULL) {
            log_error(kernel_log, "Error: Recibida respuesta de CPU %d para PID %d que no existe en las colas. Descartando.", cpu->id_cpu, respuesta.pid);
        } else {
            // 4. Procesar la respuesta con el PCB encontrado
            procesar_respuesta_cpu(pcb, respuesta, cpu);

            // 5. Liberar la CPU a menos que se trate de INIT_PROC
            // Se debe proteger el acceso a la estructura de la CPU
            if (respuesta.motivo != SYS_INIT_PROC) {
                pthread_mutex_lock(&cpu->mutex);
                cpu->proceso_actual = NULL;
                pthread_mutex_unlock(&cpu->mutex);
                sem_post(&sem_cpu_libre);
            }
        }
        
        // 6. Liberar la memoria del paquete recibido
        destruir_paquete(paquete);
        
        // NOTA: Los strings de la respuesta (archivo y dispositivo) se liberan en la función procesar_respuesta_cpu,
        // lo que es consistente con tu implementación original.
    }

    return NULL;
}

t_pcb* buscar_pcb_por_pid(uint32_t pid) {
    // Buscar en todas las colas
    t_pcb* encontrado = buscar_en_cola(cola_global_de_pcb, pid);
    if (!encontrado) encontrado = buscar_en_cola(cola_new, pid);
    if (!encontrado) encontrado = buscar_en_cola(cola_ready, pid);
    if (!encontrado) encontrado = buscar_en_cola(cola_susp_ready, pid);
    if (!encontrado) encontrado = buscar_en_cola(cola_susp_blocked, pid);
    if (!encontrado) encontrado = buscar_en_cola(cola_blocked, pid);
    return encontrado;
}

t_pcb* buscar_en_cola(t_squeue* cola, uint32_t pid) {
    t_pcb* actual = NULL;
    
    // Asumiendo que tienes una forma de iterar directamente
    for(int i = 0; i < squeue_size(cola); i++) {
        actual = squeue_get(cola, i);
        if(actual != NULL && actual->pid == pid) {
            return actual;
        }
    }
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
    //tiempo_ejecucion_actual = respuesta.rafaga_ejecutada;
    pcb->tiempo_ejecutado += respuesta.rafaga_ejecutada;

    if (respuesta.motivo == INTERRUPCION_IO || respuesta.motivo == SYS_DUMP_MEMORY) {
        actualizar_estimacion_rafaga(pcb);
    }
    
    // Manejar según el motivo de devolución
    switch (respuesta.motivo) {          
        case INTERRUPCION_IO:
            log_info(kernel_log, "## (%d) - Solicito syscall: IO", pcb->pid);
            syscall_io(pcb, respuesta.dispositivo, respuesta.tiempo);
            free(respuesta.dispositivo);
            break;
            
        case FIN_PROCESO: 
            log_info(kernel_log, "## (%d) - Solicito syscall: EXIT", pcb->pid);
            syscall_exit(pcb);
            break;

        case SYS_DUMP_MEMORY:
            log_info(kernel_log, "## (%d) - Solicito syscall: DUMP_MEMORY", pcb->pid);
            //agregar_a_dump_blocked(pcb); //supongo que no hay lista de bloqueados por dump
            syscall_dump_memory(pcb);
            break;
        case SYS_INIT_PROC:
            log_info(kernel_log, "## (%d) - Solicito syscall: INIT_PROC", pcb->pid);
            syscall_init_proc(respuesta.archivo, respuesta.tamanio);
            free(respuesta.archivo);
            // En esta syscall no se replanifica
            break;
        case INTERRUPCION_SRT:
            log_debug(kernel_log_debug, "## (%d) - Proceso devuelto por INTERRUPCION_SRT", pcb->pid);
            pcb->estimacion_rafaga = pcb->estimacion_rafaga_al_dispatch - respuesta.rafaga_ejecutada;  //es el tiempo restante 
            pcb_cambio_estado(pcb, READY);
            squeue_push(cola_ready, pcb);
            sem_post(&sem_procesos_en_ready);
            break;
            
        default:
            log_error(kernel_log, "## (%d) - Motivo de devolución desconocido: %d", pcb->pid, respuesta.motivo);
            pcb_cambio_estado(pcb, READY);
            squeue_push(cola_ready, pcb);
            evaluar_desalojo_srt(pcb);
            sem_post(&sem_procesos_en_ready);
            break;
    }
}
/*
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
        log_info(kernel_log, "## (%d) - Desalojado por algoritmo SJF/SRT", pcb_a_desalojar->pid);

        pthread_mutex_unlock(&mutex_cpus);
        // Desalojar el proceso
        enviar_interrupcion_cpu(pcb_a_desalojar->pid, cpu_a_desalojar->id_cpu);
    }
    
    pthread_mutex_unlock(&mutex_cpus);
}*/
/*
void evaluar_desalojo_srt(t_pcb* pcb_nuevo) {
    if (strcmp(ALGORITMO_CORTO_PLAZO, "SRT") != 0) return;
    
    log_warning(kernel_log_debug, "hola1");
    
    // Verificar si hay CPUs libres (condición corregida)
    int cpus_ocupadas = list_count_satisfying(cpus_conectadas, cpu_esta_ocupada);
    if (cpus_ocupadas < list_size(cpus_conectadas)) {
        log_debug(kernel_log_debug, "Hay CPUs libres, no desalojar");
        return;
    }
    log_warning(kernel_log_debug, "hola2 - No hay CPUs libres, evaluando desalojo");
    
    pthread_mutex_lock(&mutex_cpus);
    
    t_cpu* cpu_victima = NULL;
    t_pcb* pcb_victima = NULL;
    double menor_ventaja = 0;
    
    // Calcular tiempo restante del nuevo proceso (no ha ejecutado nada aún)
    double restante_nuevo = pcb_nuevo->estimacion_rafaga;
    
    // Buscar proceso en ejecución con mayor tiempo restante que sea mayor que el nuevo
    for (int i = 0; i < list_size(cpus_conectadas); i++) {
        t_cpu* cpu = list_get(cpus_conectadas, i);
        pthread_mutex_lock(&cpu->mutex);
        
        if (cpu->proceso_actual) {
            t_pcb* pcb_actual = cpu->proceso_actual;
            
            // Pausar cronómetro para calcular tiempo exacto
            double tiempo_transcurrido = pausar_cronometro(pcb_actual);
            double restante_actual = pcb_actual->estimacion_rafaga - tiempo_transcurrido;
            log_debug(kernel_log_debug, "restante_actual: %f", restante_actual);
            
            if (restante_actual < 0) restante_actual = 0;
            
            // Si el nuevo proceso tiene menor tiempo restante
            if (restante_nuevo < restante_actual) {
                double ventaja = restante_actual - restante_nuevo;
                
                if (ventaja > menor_ventaja) {
                    menor_ventaja = ventaja;
                    cpu_victima = cpu;
                    pcb_victima = pcb_actual;
                }
            }
            
            // Reanudar cronómetro si no es seleccionado
            if (pcb_actual != pcb_victima) {
                continuar_cronometro(pcb_actual);
            }
        }
        
        pthread_mutex_unlock(&cpu->mutex);
    }
    log_warning(kernel_log_debug, "hola3");
    
    if (cpu_victima && pcb_victima) {
        log_warning(kernel_log_debug, "hola4 - Desalojando PID %d", pcb_victima->pid);
        // Solo pausamos el cronómetro (la actualización se hará en procesar_respuesta_cpu)
        pausar_cronometro(pcb_victima);
        pcb_victima->tiempo_ejecutado = 0;  // Reiniciamos el contador
        
        log_info(kernel_log, "## (%d) - Desalojado por algoritmo SRT", pcb_victima->pid);
        
        pthread_mutex_unlock(&mutex_cpus);
        enviar_interrupcion_cpu(pcb_victima->pid, cpu_victima->id_cpu);
    }
    
    pthread_mutex_unlock(&mutex_cpus);
}*/

void evaluar_desalojo_srt(t_pcb* pcb_nuevo_en_ready) {
    if (strcmp(ALGORITMO_CORTO_PLAZO, "SRT") != 0) {
        return;
    }
    
    // 4) Que no se hagan desalojos cuando hay cpus libres
    // Contar CPUs ocupadas para saber si hay alguna libre
    pthread_mutex_lock(&mutex_cpus); // Bloquea la lista de CPUs para una lectura consistente
    int cpus_ocupadas_count = 0;
    for (int i = 0; i < list_size(cpus_conectadas); i++) {
        t_cpu* cpu = list_get(cpus_conectadas, i);
        pthread_mutex_lock(&cpu->mutex); // Bloquea cada CPU individualmente
        if (cpu->proceso_actual != NULL) { // Si hay un proceso asignado, la CPU está ocupada
            cpus_ocupadas_count++;
        }
        pthread_mutex_unlock(&cpu->mutex); // Libera el mutex de la CPU individual
    }
    
    // Si la cantidad de CPUs ocupadas es menor que el total de CPUs, significa que hay CPUs libres.
    if (cpus_ocupadas_count < list_size(cpus_conectadas)) {
        log_debug(kernel_log_debug, "Hay CPUs libres (%d de %d), no se evalúa desalojo por SRT.", cpus_ocupadas_count, list_size(cpus_conectadas));
        pthread_mutex_unlock(&mutex_cpus); 
        return; 
    }
    log_debug(kernel_log_debug, "No hay CPUs libres, evaluando desalojo para PID %d", pcb_nuevo_en_ready->pid);
    
    // Tiempo restante del nuevo proceso (ya debe estar actualizado correctamente en el PCB al entrar a READY)
    double tiempo_restante_nuevo = pcb_nuevo_en_ready->estimacion_rafaga;
    if (tiempo_restante_nuevo < 0) tiempo_restante_nuevo = 0;

    t_cpu* cpu_victima = NULL;
    t_pcb* pcb_victima = NULL;
    double mayor_tiempo_restante_en_exec = -1; // Para encontrar el proceso más largo entre los desalojables

    // 2) Se fija para todos los procesos que se están ejecutando en las distintas CPUs
    for (int i = 0; i < list_size(cpus_conectadas); i++) {
        t_cpu* cpu = list_get(cpus_conectadas, i);
        pthread_mutex_lock(&cpu->mutex); // Bloquear la CPU individual para acceder a su proceso

        if (cpu->proceso_actual != NULL) {
            t_pcb* pcb_actual = cpu->proceso_actual;
            
            // Calcular tiempo transcurrido en la ráfaga actual usando el timestamp de dispatch
            // Aquí es donde el "cronómetro" se "pausa" para la evaluación.
            // Es el tiempo transcurrido desde que se despachó hasta ahora.
            uint64_t tiempo_transcurrido_ms = get_current_time_milliseconds() - pcb_actual->tiempo_inicio_dispatch;
            
            // Calcular el tiempo restante ACTUAL de la ráfaga en ejecución.
            // IMPORTANTE: Usamos `estimacion_rafaga_al_dispatch` porque es la estimación ORIGINAL de ESTA ráfaga,
            // y no `estimacion_rafaga` que podría haberse modificado si el proceso ya fue preempido antes.
            double tiempo_restante_actual = pcb_actual->estimacion_rafaga_al_dispatch - (double)tiempo_transcurrido_ms;
            
            if (tiempo_restante_actual < 0) tiempo_restante_actual = 0; // Asegurar no negativo

            log_debug(kernel_log_debug, "  - PID %d (ejecutando): EI al dispatch: %.3f ms | Transcurrido: %llu ms | Restante calculado: %.3f ms",
                      pcb_actual->pid, pcb_actual->estimacion_rafaga_al_dispatch, tiempo_transcurrido_ms, tiempo_restante_actual);

            // Si el nuevo proceso (`pcb_nuevo_en_ready`) es más corto que el proceso actual en ejecución
            if (tiempo_restante_nuevo < tiempo_restante_actual) {
                // Buscamos el proceso en ejecución que tiene el MAYOR tiempo restante,
                // entre todos los que son más largos que el pcb_nuevo_en_ready.
                // Esto nos da el mejor candidato para desalojar.
                if (cpu_victima == NULL || tiempo_restante_actual > mayor_tiempo_restante_en_exec) {
                    mayor_tiempo_restante_en_exec = tiempo_restante_actual;
                    cpu_victima = cpu;
                    pcb_victima = pcb_actual;
                }
            }
        }
        pthread_mutex_unlock(&cpu->mutex); // Libera el mutex de la CPU individual
    }
    
    // Si se encontró un proceso para desalojar
    if (cpu_victima != NULL) {
        log_info(kernel_log, "## (%d) - Desalojado por algoritmo SRT (nuevo proceso %d)", pcb_victima->pid, pcb_nuevo_en_ready->pid);
        
        pthread_mutex_unlock(&mutex_cpus); // Libera el mutex global antes de enviar la interrupción
                                          // Esto es crucial para evitar deadlocks si enviar_interrupcion_cpu bloquea.
        // Envía la interrupción a la CPU de la víctima
        enviar_interrupcion_cpu(pcb_victima->pid, cpu_victima->id_cpu);
    } else {
        pthread_mutex_unlock(&mutex_cpus); // Si no se desaloja, libera el mutex global
    }
}

void actualizar_estimacion_rafaga(t_pcb* pcb) {
    double estimacion_anterior = pcb->estimacion_rafaga; // Est(n)
    double rafaga_real = pcb->tiempo_ejecutado;  // R(n)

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

void* planificador_mediano_plazo (void* args) {
    t_pcb* pcb = (t_pcb*)args;

    // Esperar el tiempo de suspensión configurado
    //usleep(TIEMPO_SUSPENSION * 1000); // Convertir ms a μs

    // Esperar el tiempo de suspensión o hasta que se cancele
    for (int i = 0; i < TIEMPO_SUSPENSION; i += 100) {
        usleep(100 * 1000); // Dormir en bloques de 100ms
        
        pthread_mutex_lock(&pcb->mutex);
        bool debe_continuar = (pcb->estado_actual == BLOCKED);
        pthread_mutex_unlock(&pcb->mutex);
        
        if (!debe_continuar) {
            return NULL; // El proceso ya no está bloqueado
        }
    }


    pthread_mutex_lock(&pcb->mutex);
    if (pcb->estado_actual == BLOCKED) {
        pthread_mutex_unlock(&pcb->mutex);

        pcb_cambio_estado(pcb, SUSP_BLOCKED);

        if (enviar_a_swap(pcb->pid)) {
            suspender_proceso(pcb);
        } else {
            pcb_cambio_estado(pcb, BLOCKED);
            log_error(kernel_log, "Error al suspender proceso PID %d a SWAP", pcb->pid);
        }
    } else {
        pthread_mutex_unlock(&pcb->mutex);
    }

    return NULL;
}

void suspender_proceso(t_pcb* pcb) {
    squeue_push(cola_susp_blocked, pcb);
    remover_de_cola_por_pid(cola_blocked, pcb->pid);
    sem_post(&sem_espacio_memoria);
    sem_post(&sem_nuevo_proceso);
    log_debug(kernel_log_debug, "Proceso PID %d suspendido a SWAP", pcb-> pid);
}

bool enviar_a_swap(uint32_t pid) {
    // EN COMPARACION CON LAS PRIMERA CONEXIONES A MEMORIA HICE POCAS VERIFICACIONES, TAL VEZ DEBA AGREGARLAS
    int socket_memoria = conectar_a_memoria();
    if (socket_memoria == -1) return false;

    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pid);  
    
    t_paquete* paquete = crear_paquete(SUSPENSION_PROCESO, buffer);
    enviar_paquete(paquete, socket_memoria);
    destruir_paquete(paquete);
    
    // Esperar respuesta
    t_paquete* respuesta = recibir_paquete(socket_memoria);
    bool resultado = false;
    
    if (respuesta && respuesta->codigo_operacion == RESPUESTA_SUSPENSION) { 
        resultado = extraer_int_buffer(respuesta->buffer);
    }
    
    if (respuesta) destruir_paquete(respuesta);
    desconectar_de_memoria(socket_memoria);
    
    return resultado;
}

// Cuando un proceso en SUSP_READY puede volver a READY, osea pasar de disco a memoria
bool desuspender_proceso(uint32_t pid) {
    int socket_memoria = conectar_a_memoria();
    if (socket_memoria == -1) return false;

    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pid);

    // Operación SWAP-IN 
    t_paquete* paquete = crear_paquete(DESUSPENDER_PROCESO, buffer); 
    enviar_paquete(paquete, socket_memoria);
    destruir_paquete(paquete);

    // Esperar respuesta
    t_paquete* respuesta = recibir_paquete(socket_memoria);
    bool resultado = false;
    
    if (respuesta->codigo_operacion == RESPUESTA_DESUSPENDER_PROCESO) {
        resultado = extraer_int_buffer(respuesta->buffer);
        if(resultado) {
            log_debug(kernel_log_debug, "Memoria permitio que se desuspenda el proceso");
        } else {
            log_debug(kernel_log_debug, "Memoria no permitio desuspender proceso pid: %d", pid);
        }
    } else {
        log_error(kernel_log, "Respuesta inesperada");
    }
    
    destruir_paquete(respuesta);
    desconectar_de_memoria(socket_memoria);
    return resultado;
}

uint64_t get_current_time_milliseconds() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
}

