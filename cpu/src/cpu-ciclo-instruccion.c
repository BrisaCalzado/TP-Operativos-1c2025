#include <cpu-ciclo-instruccion.h>
#include <cpu-paginacion.h>

void ciclo_de_instruccion() {
    clock_t inicio_rafaga = 0;
    uint32_t duracion_rafaga = 0;

    while(1) {

        sem_wait(&sem_ciclo_instruccion);
        
        pthread_mutex_lock(&contexto_actual.mutex);
        contexto_actual.ejecutando = true;
        pthread_mutex_unlock(&contexto_actual.mutex);

        inicio_rafaga = tiempo_actual_ms();

        while(contexto_actual.ejecutando) {
        
            //FETCH
            uint32_t pid, pc;
            pthread_mutex_lock(&contexto_actual.mutex);
            pid = contexto_actual.pid;
            pc = contexto_actual.pc;
            pthread_mutex_unlock(&contexto_actual.mutex);
            
            char* instruccion = fetch(pid, pc);
            if(instruccion == NULL) {
                log_debug(cpu_log_debug, "PID: %d - Error al obtener instrucción en PC: %d", pid, pc);
                free(instruccion);
                duracion_rafaga = tiempo_actual_ms() - inicio_rafaga;
                enviar_interrupcion_al_kernel(ERROR_PROCESO, duracion_rafaga);
                ejecutando_cambia_FALSE();
                continue;
            }

            //Log obligatorio
            log_info(cpu_log, "## PID: %d - FETCH - Program Counter: %d", pid, pc);

            //DECODE  

            char** partes = string_split(instruccion, " "); //Divide la instrucción (ej. "WRITE 8 Hola") en partes: ["WRITE", "8", "Hola", NULL]
            
            if(partes == NULL || partes[0] == NULL) {
                log_debug(cpu_log_debug, "PID: %d - Instrucción inválida: %s", pid, instruccion);
                free(instruccion);
                string_array_free(partes); 
                duracion_rafaga = tiempo_actual_ms() - inicio_rafaga;
                enviar_interrupcion_al_kernel(ERROR_PROCESO, duracion_rafaga);  
                ejecutando_cambia_FALSE();
                continue;
            }

            //EXECUTE
            t_motivo_devolucion motivo = -1; //valor por defecto - no hay motivos para interrumpir

            execute(partes, &motivo);

            // Liberar recursos
            free(instruccion);
            string_array_free(partes); 

            //Envío mi propia interrupción si tengo un motivo para hacerlo (syscall, exit, error, IO, excepto INIT_PROC)
            if (motivo != -1) {
                duracion_rafaga = tiempo_actual_ms() - inicio_rafaga;
                log_debug(cpu_log_debug, "Rafaga ejecutada: %d", duracion_rafaga);
                enviar_interrupcion_al_kernel(motivo, duracion_rafaga);
                
                if(motivo != SYS_INIT_PROC){
                    ejecutando_cambia_FALSE();  
                    continue;
                }
            }

            //CHECK INTERRUPT
            pthread_mutex_lock(&mutex_interrupcion);
            if(interrupcion_recibida) {
                duracion_rafaga = tiempo_actual_ms() - inicio_rafaga;
                log_debug(cpu_log_debug, "Interrupción de Kernel en Ciclo de Instrucciones");
                enviar_interrupcion_al_kernel(INTERRUPCION_SRT, duracion_rafaga);
                interrupcion_recibida = false;
                ejecutando_cambia_FALSE();
            }
            pthread_mutex_unlock(&mutex_interrupcion);
        } 
    }
}


char* fetch(uint32_t pid, uint32_t pc) {
    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pid);
    cargar_uint32_buffer(buffer, pc);
    
    t_paquete* paquete = crear_paquete(OPCODE_OBTENER_INSTRUCCION, buffer);
    enviar_paquete(paquete, fd_memoria);
    destruir_paquete(paquete);

    t_paquete* respuesta = recibir_paquete(fd_memoria);

      if (respuesta == NULL || respuesta->codigo_operacion != OPCODE_INSTRUCCION) {
        if (respuesta) destruir_paquete(respuesta);
        return NULL;
    }

    char* instruccion = extraer_string_buffer(respuesta->buffer);
    destruir_paquete(respuesta);

    log_debug(cpu_log_debug, "### PID: %d - Obtener instrucción: %d - Instrucción: %s", pid, pc, instruccion);

    return instruccion;
}

void string_array_free(char** array) {
    if (array == NULL) return;
    
    for(int i = 0; array[i] != NULL; i++) {
        free(array[i]);
    }
    free(array);
}

void enviar_interrupcion_al_kernel(t_motivo_devolucion motivo, uint32_t duracion_rafaga) {
    t_buffer* buffer = crear_buffer();
    
    pthread_mutex_lock(&contexto_actual.mutex);
    cargar_uint32_buffer(buffer, contexto_actual.pid); 
    cargar_uint32_buffer(buffer, contexto_actual.pc);
    pthread_mutex_unlock(&contexto_actual.mutex);
    cargar_uint32_buffer(buffer, motivo); 
    cargar_uint32_buffer(buffer, duracion_rafaga);

    switch (motivo) {
        case SYS_INIT_PROC:
            pthread_mutex_lock(&contexto_actual.mutex);
            cargar_string_buffer(buffer, contexto_actual.nombre_archivo); 
            cargar_uint32_buffer(buffer, contexto_actual.tamanio);
            pthread_mutex_unlock(&contexto_actual.mutex);
            cargar_string_buffer(buffer, ""); 
            cargar_uint32_buffer(buffer, 0);
            break;
        case INTERRUPCION_IO:
            cargar_string_buffer(buffer, ""); 
            cargar_uint32_buffer(buffer, 0);
            pthread_mutex_lock(&contexto_actual.mutex);
            cargar_string_buffer(buffer, contexto_actual.dispositivo); 
            cargar_uint32_buffer(buffer, contexto_actual.tiempo_io);
            pthread_mutex_unlock(&contexto_actual.mutex);
            break;
        default: //por si es exit o dump memory q no tienen ningun parametro
            cargar_string_buffer(buffer, ""); 
            cargar_uint32_buffer(buffer, 0); 
            cargar_string_buffer(buffer, "");
            cargar_uint32_buffer(buffer, 0);  
            break;
    }

    t_paquete* paquete = crear_paquete(RESPUESTA_DISPATCH, buffer);
    enviar_paquete(paquete, fd_kernel_dispatch);
    destruir_paquete(paquete);
    
    log_debug(cpu_log_debug, "## PID: %d - Enviando interrupción al Kernel - PC: %d - Motivo: %s",contexto_actual.pid, contexto_actual.pc, motivo_a_string(motivo));

}

const char* motivo_a_string(t_motivo_devolucion motivo) {
    switch (motivo) {
        case SYS_DUMP_MEMORY: return "DUMP_MEMORY";
        case SYS_INIT_PROC:   return "INIT_PROC";
        case INTERRUPCION_IO: return "INTERRUPCION_IO";
        case FIN_PROCESO:     return "FIN_PROCESO";
        case ERROR_PROCESO:   return "ERROR_PROCESO";
        case INTERRUPCION_SRT:return "INTERRUPCION_SRT";
        default:              return "DESCONOCIDO";
    }
}

void execute(char** partes_instruccion, t_motivo_devolucion* motivo) {
    char* operacion = partes_instruccion[0];
    pthread_mutex_lock(&contexto_actual.mutex);
    uint32_t pid = contexto_actual.pid;
    pthread_mutex_unlock(&contexto_actual.mutex);
    bool pc_fue_modificado = false;

    if (strcmp(operacion, "NOOP") == 0) {
        ejecutar_NOOP(pid);   
    }
    else if (strcmp(operacion, "WRITE") == 0) {
        ejecutar_WRITE(pid, partes_instruccion);
    }
    else if (strcmp(operacion, "READ") == 0) {
        ejecutar_READ(pid, partes_instruccion);
    }
    else if (strcmp(operacion, "GOTO") == 0) {
        ejecutar_GOTO(pid, partes_instruccion);
        pc_fue_modificado = true;
    }
    else if (es_syscall(operacion)) {
        *motivo = manejar_syscall(pid, partes_instruccion);
    }
    else {
        log_error(cpu_log_debug, "PID: %d - Instrucción desconocida: %s", pid, operacion);
        *motivo = ERROR_PROCESO;
    }

    if(!pc_fue_modificado){
        incrementar_PC(); 
    }
}

void ejecutar_NOOP(uint32_t pid){
    //log obligatorio
    log_info(cpu_log, "## PID: %d - Ejecutando: NOOP", pid); //Log obligatorio
}

void ejecutar_WRITE(uint32_t pid, char** partes_instruccion) {

    if (!validar_parametros("WRITE", partes_instruccion, 2, pid)) return;

    uint32_t dir_logica = strtol(partes_instruccion[1], NULL, 10); 
    char* dato = partes_instruccion[2];  

    log_info(cpu_log, "## PID: %d - Ejecutando: WRITE - Dir. Lógica: %d - Dato: %s", pid, dir_logica, dato);

    uint32_t pagina = dir_logica / config_paginacion.tam_pagina;
    uint32_t desplazamiento = dir_logica % config_paginacion.tam_pagina;

    //CACHE habilitada
    if (config_paginacion.cache_habilitada) {
        usleep(RETARDO_CACHE * 1000); 
        t_entrada_cache* entrada = cache_buscar_entrada(pid, pagina, dir_logica);

        if (entrada != NULL) {
            
            memcpy(entrada->contenido + desplazamiento, dato, strlen(dato));
            pthread_mutex_lock(&cache.mutex);
            entrada->modificada = true;
            entrada->referencia = true;
            pthread_mutex_unlock(&cache.mutex);
            log_info(cpu_log, "PID: %d - WRITE - Valor: %s", pid, dato);
            return;
        }        
        log_debug(cpu_log_debug, "Error al escribir en cache");;
        return;
    }

    //CACHE deshabilitada
    uint32_t dir_fisica = traducir_direccion(dir_logica, pid);

    if (dir_fisica == -1) {
        log_error(cpu_log_debug, "PID: %d - Error en traducción de dirección lógica: %d", pid, dir_logica);
        return;
    }

    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pid);
    cargar_uint32_buffer(buffer, dir_fisica);
    cargar_string_buffer(buffer, dato);

    t_paquete* paquete = crear_paquete(OPCODE_WRITE, buffer);
    enviar_paquete(paquete, fd_memoria);
    destruir_paquete(paquete);

    log_info(cpu_log, "PID: %d - WRITE - Dirección física: %d - Valor: %s", pid, dir_fisica, dato);
}

void ejecutar_READ(uint32_t pid, char** partes_instruccion) {

    if (!validar_parametros("READ", partes_instruccion, 2, pid)) return;

    uint32_t dir_logica = strtol(partes_instruccion[1], NULL, 10);
    uint32_t tamanio = atoi(partes_instruccion[2]);

    log_info(cpu_log, "## PID: %d - Ejecutando: READ - Dir. Lógica: %d - Tamaño: %d", pid, dir_logica, tamanio);

    uint32_t pagina = dir_logica / config_paginacion.tam_pagina;
    char* valor_leido = NULL;

    //CACHE habilitada
    if (config_paginacion.cache_habilitada) {
        usleep(RETARDO_CACHE * 1000); 
        valor_leido = cache_leer_entrada(pid, pagina, tamanio, dir_logica);
        
        if (valor_leido != NULL) {
            log_info(cpu_log, "PID: %d - READ - Valor: %s", pid, valor_leido);
            printf("Valor leído: %s\n", valor_leido);
            free(valor_leido);
            return;
        }
    
        log_debug(cpu_log_debug, "Error al leer de cache");;
        return;     
    }

    uint32_t dir_fisica = traducir_direccion(dir_logica, pid);
    
    if (dir_fisica == -1) {
        log_error(cpu_log_debug, "Error en traducción");
        return;
    }

    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pid);
    cargar_uint32_buffer(buffer, dir_fisica);
    cargar_uint32_buffer(buffer, tamanio);

    t_paquete* paquete = crear_paquete(OPCODE_READ, buffer);
    enviar_paquete(paquete, fd_memoria);
    destruir_paquete(paquete);

    t_paquete* respuesta = recibir_paquete(fd_memoria);
    if (!respuesta || respuesta->codigo_operacion != OPCODE_VALOR_MEMORIA) {
        if (respuesta) destruir_paquete(respuesta);
        log_error(cpu_log_debug, "Error al leer de memoria");
        return;
    }
    valor_leido = extraer_string_buffer(respuesta->buffer);
    
    destruir_paquete(respuesta);

    //LOG OBLIGATORIO
    log_info(cpu_log, "PID: %d - READ - Dir. Física: %d - Valor: %s", pid, dir_fisica, valor_leido);
    printf("Valor leído: %s\n", valor_leido);
    free(valor_leido);

    return;
}

void ejecutar_GOTO(uint32_t pid, char** partes_instruccion) {
 
    if (!validar_parametros("GOTO", partes_instruccion, 1, pid)) return; 

    uint32_t nuevo_pc = atoi(partes_instruccion[1]);

    // Log obligatorio
    log_info(cpu_log, "## PID: %d - Ejecutando: GOTO - Nuevo PC: %d", pid, nuevo_pc);

    actualizar_PC(nuevo_pc);
}

// Syscalls 

bool es_syscall(char* instruccion) {
    
    return strcmp(instruccion, "IO") == 0 || 
        strcmp(instruccion, "INIT_PROC") == 0 ||
        strcmp(instruccion, "DUMP_MEMORY") == 0 ||
        strcmp(instruccion, "EXIT") == 0;
}

t_motivo_devolucion manejar_syscall(uint32_t pid, char** partes_instruccion) {
    
    char* syscall = partes_instruccion[0];
    t_motivo_devolucion motivo;
    
    if (strcmp(syscall, "IO") == 0) {
        motivo = INTERRUPCION_IO;
        manejar_syscall_IO(pid, partes_instruccion);
    }
    else if (strcmp(syscall, "INIT_PROC") == 0) {
        motivo = SYS_INIT_PROC;
        manejar_syscall_INIT_PROC(pid, partes_instruccion);
    }
    else if (strcmp(syscall, "DUMP_MEMORY") == 0) {
        motivo = SYS_DUMP_MEMORY;
        manejar_syscall_DUMP_MEMORY(pid);
    }
    else if (strcmp(syscall, "EXIT") == 0) {
        motivo = FIN_PROCESO;
        manejar_syscall_EXIT(pid);
    }

   return motivo;
}

void manejar_syscall_IO(uint32_t pid, char** partes_instruccion) {

    if (!validar_parametros("IO", partes_instruccion, 2, pid)) return;

    log_info(cpu_log, "## PID: %d - Ejecutando: SYSCALL IO - Dispositivo: %s - Tiempo: %d", pid, strdup(partes_instruccion[1]), atoi(partes_instruccion[2]));

    pthread_mutex_lock(&contexto_actual.mutex);
    contexto_actual.dispositivo = strdup(partes_instruccion[1]);
    contexto_actual.tiempo_io = atoi(partes_instruccion[2]);
    pthread_mutex_unlock(&contexto_actual.mutex);

     if(config_paginacion.cache_habilitada) {
        cache_limpiar_por_proceso(pid);
        log_warning(cpu_log_debug, "## PID: %d - se limpio el proceso de la cache", pid);
    }
    if(config_paginacion.tlb_habilitada) {
        tlb_limpiar_por_proceso(pid);
        log_warning(cpu_log_debug, "## PID: %d - se limpio el proceso de la tlb", pid);

    }
   
}

void manejar_syscall_INIT_PROC(uint32_t pid, char** partes_instruccion) {
    
    if (!validar_parametros("INIT_PROC", partes_instruccion, 2, pid)) return;

    log_info(cpu_log, "## PID: %d - Ejecutando: SYSCALL INIT_PROC - Archivo: %s - Tamanio: %d", pid, strdup(partes_instruccion[1]), atoi(partes_instruccion[2]));

    pthread_mutex_lock(&contexto_actual.mutex);
    contexto_actual.nombre_archivo = strdup(partes_instruccion[1]);
    contexto_actual.tamanio = atoi(partes_instruccion[2]);
    pthread_mutex_unlock(&contexto_actual.mutex);
}

void manejar_syscall_DUMP_MEMORY(uint32_t pid){

    log_info(cpu_log, "## PID: %d - Ejecutando: SYSCALL DUMP_MEMORY", pid);

    if(config_paginacion.cache_habilitada) {
        cache_limpiar_por_proceso(pid);
        log_warning(cpu_log_debug, "## PID: %d - se limpio el proceso de la cache", pid);

    }
    if(config_paginacion.tlb_habilitada) {
        tlb_limpiar_por_proceso(pid);
        log_warning(cpu_log_debug, "## PID: %d - se limpio el proceso de la tlb", pid);

    }
}

void manejar_syscall_EXIT(uint32_t pid){

    log_info(cpu_log, "## PID: %d - Ejecutando: SYSCALL EXIT", pid);

    if(config_paginacion.cache_habilitada) {
        cache_limpiar_por_proceso(pid);
    }
    if(config_paginacion.tlb_habilitada) {
        tlb_limpiar_por_proceso(pid);
    }
}

// Funciones Generales
bool validar_parametros(const char* nombre_instruccion, char** partes_instruccion, 
                       int parametros_esperados, uint32_t pid) {
    
    int parametros_recibidos = contar_parametros(partes_instruccion) - 1; 
    
    if (parametros_recibidos < parametros_esperados) {
        log_error(cpu_log_debug, "PID: %d - %s requiere %d parámetros (recibió %d)", 
                 pid, nombre_instruccion, parametros_esperados, parametros_recibidos);
        return false;
    }
    return true;
}

int contar_parametros(char** partes_instruccion) {
    if (partes_instruccion == NULL) return 0;
    int contador = 0;
    
    while (partes_instruccion[contador] != NULL) { 
        contador++;
    }
    return contador;
}

uint32_t tiempo_actual_ms() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
}

// Monitores
void incrementar_PC(){
    pthread_mutex_lock(&contexto_actual.mutex);
    contexto_actual.pc++;
    pthread_mutex_unlock(&contexto_actual.mutex);
}

void actualizar_PC(uint32_t nuevo_pc) {
    pthread_mutex_lock(&contexto_actual.mutex);
    contexto_actual.pc = nuevo_pc;
    pthread_mutex_unlock(&contexto_actual.mutex);
}

void ejecutando_cambia_FALSE(){
    pthread_mutex_lock(&contexto_actual.mutex);
    contexto_actual.ejecutando = false;
    pthread_mutex_unlock(&contexto_actual.mutex);
}