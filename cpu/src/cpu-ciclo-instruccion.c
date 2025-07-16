#include <cpu-ciclo-instruccion.h>
#include <cpu-paginacion.h>

void ciclo_de_instruccion() {
    while(1) {
        // Verificar si hay proceso en ejecución
        pthread_mutex_lock(&contexto_actual.mutex);
        bool ejecutando = contexto_actual.ejecutando;
        pthread_mutex_unlock(&contexto_actual.mutex);
 
        //si no hay nada ejecutando duerme 1 milisegundo antes de volver a preguntar
        //vuelve al inicio del loop
        if(!ejecutando) { 
            usleep(1000);
            continue;
        }

        clock_t inicio_rafaga = clock();

        // 1. FETCH
        uint32_t pid, pc;
        pthread_mutex_lock(&contexto_actual.mutex);
        pid = contexto_actual.pid;
        pc = contexto_actual.pc;
        pthread_mutex_unlock(&contexto_actual.mutex);

        char* instruccion = fetch(pid, pc);
        if(instruccion == NULL) {
            log_debug(cpu_log_debug, "PID: %d - Error al obtener instrucción en PC: %d", pid, pc);
            ejecutando_cambia_FALSE();
            continue;
        }

        //Log obligatorio
        log_info(cpu_log, "## PID: %d - FETCH - Program Counter: %d", pid, pc);

        // 2. DECODE  
        char** partes = string_split(instruccion, " "); //Divide la instrucción (ej. "WRITE 8 Hola") en partes: ["WRITE", "8", "Hola", NULL]
        if(partes == NULL || partes[0] == NULL) {
            log_debug(cpu_log_debug, "PID: %d - Instrucción inválida: %s", pid, instruccion);
            free(instruccion);
            ejecutando_cambia_FALSE();
            continue;
        }

        // 3. EXECUTE
        t_motivo_devolucion motivo = -1; //valor por defecto - no hay motivos para interrumpir

        execute(partes, &motivo);

        // Liberar recursos
        free(instruccion);
        string_array_free(partes); 

        clock_t fin_rafaga = clock();
        uint32_t duracion_rafaga = (uint32_t) round(((fin_rafaga - inicio_rafaga) / (double)CLOCKS_PER_SEC) * 1000.0);
        //clicks por segundo
        //por mil para los milisegundos


        //Envío mi propia interrupción si tengo un motivo para hacerlo
        if (motivo != -1) {
            enviar_interrupcion_al_kernel(motivo, duracion_rafaga);
            if(motivo != SYS_INIT_PROC){
                ejecutando_cambia_FALSE();  
                continue;
            }
        }

        // 4. CHECK INTERRUPT
        pthread_mutex_lock(&mutex_interrupcion);
        if(interrupcion_recibida) {
            log_debug(cpu_log_debug, "Interrupción de Kernel en Ciclo de Instrucciones");
            enviar_interrupcion_al_kernel(INTERRUPCION_SRT, duracion_rafaga);
            interrupcion_recibida = false;
            ejecutando_cambia_FALSE();
        }
        pthread_mutex_unlock(&mutex_interrupcion);

         
    }
}

char* fetch(uint32_t pid, uint32_t pc) {
    // Crear y enviar solicitud a memoria
    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pid);
    cargar_uint32_buffer(buffer, pc);
    
    t_paquete* paquete = crear_paquete(OPCODE_OBTENER_INSTRUCCION, buffer);
    log_debug(cpu_log, "Enviando paquete OPCODE_OBTENER_INSTRUCCION: pid=%d pc=%d buffer_size=%d", pid, pc, buffer->size);
    enviar_paquete(paquete, fd_memoria);
    destruir_paquete(paquete);

    // Esperar respuesta de memoria
    t_paquete* respuesta = recibir_paquete(fd_memoria);
    log_debug(cpu_log, "Recibí paquete de Memoria: opcode=%d, tam=%d", respuesta->codigo_operacion, respuesta->buffer->size);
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
    
    // Cargar los datos necesarios para la respuesta
    cargar_uint32_buffer(buffer, contexto_actual.pid);  // PID del proceso
    cargar_uint32_buffer(buffer, contexto_actual.pc);// PC actualizado
    cargar_uint32_buffer(buffer, motivo);  // Motivo (para SJF con desalojo)
    cargar_uint32_buffer(buffer, duracion_rafaga);  //Duración de ráfaga

     // Agregar campos que el kernel espera (aunque no siempre se usen)
    switch (motivo) {
        case SYS_INIT_PROC:
            cargar_string_buffer(buffer, contexto_actual.nombre_archivo); 
            cargar_uint32_buffer(buffer, contexto_actual.tamanio);
            cargar_string_buffer(buffer, ""); 
            cargar_uint32_buffer(buffer, 0);
            break;
        case INTERRUPCION_IO:
            cargar_string_buffer(buffer, ""); 
            cargar_uint32_buffer(buffer, 0);
            cargar_string_buffer(buffer, contexto_actual.dispositivo); 
            cargar_uint32_buffer(buffer, contexto_actual.tiempo_io);
            break;
        default: // por si es exit o dump memory q no tienen ningun parametro
            cargar_string_buffer(buffer, ""); // campo archivo
            cargar_uint32_buffer(buffer, 0);  // campo tamanio
            cargar_string_buffer(buffer, ""); // campo dispositivo
            cargar_uint32_buffer(buffer, 0);  // campo tiempo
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
    uint32_t pid = contexto_actual.pid;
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
        incrementar_PC(); //Incrementar Program Counter
    }


}

void ejecutar_NOOP(uint32_t pid){
    //log obligatorio
    log_info(cpu_log, "## PID: %d - Ejecutando: NOOP", pid); //Log obligatorio
    // Simular tiempo de ciclo (usando retardo de configuración)
    usleep(RETARDO_CACHE * 1000);  // Convertir ms a microsegundos
   
}

void ejecutar_WRITE(uint32_t pid, char** partes_instruccion){

    // Validar parámetros
    if (!validar_parametros("WRITE", partes_instruccion, 2, pid)) return;

    // Parsear parámetros (convertirlos a tipo de dato que necesito)
    uint32_t dir_logica = strtol(partes_instruccion[1], NULL, 16); // Hexadecimal
    char* dato = partes_instruccion[2]; // "HolaMundo"

    // Traducción de dirección (MMU/TLB)
    uint32_t dir_fisica = traducir_direccion(dir_logica, pid);
    
    if (dir_fisica == -1) {
        log_error(cpu_log_debug, "PID: %d - Error en traducción de dirección: %d", pid, dir_logica);
        return;
    } //manejo de errores con la direccion
    
    // CACHE

    // Obtener número de página y marco
    uint32_t pagina = dir_logica / config_paginacion.tam_pagina;
    uint32_t marco = dir_fisica / config_paginacion.tam_pagina;

    if (config_paginacion.cache_habilitada) {
        // Usar caché
        cache_escribir_pagina(pid, pagina, marco, dato);
    } else {
        // Escritura directa a memoria

        t_buffer* buffer = crear_buffer();
        cargar_uint32_buffer(buffer, pid);        // PID del proceso
        cargar_uint32_buffer(buffer, dir_fisica); // Dirección física
        cargar_string_buffer(buffer, dato); // Dato a escribir

        // Enviar a memoria
        t_paquete* paquete = crear_paquete(OPCODE_WRITE, buffer);
        enviar_paquete(paquete, fd_memoria);
        destruir_paquete(paquete);
    }

    // Log obligatorio
    log_info(cpu_log, "## PID: %d - Ejecutando: WRITE - Dirección Física: %d - Valor: %s", 
            pid, dir_fisica, dato);

}

void ejecutar_READ(uint32_t pid, char** partes_instruccion) {
    
    // Validar parámetros
    if (!validar_parametros("READ", partes_instruccion, 2, pid)) return;

    // Parsear parámetros
    uint32_t dir_logica = strtol(partes_instruccion[1], NULL, 16); // Hexadecimal
    uint32_t tamanio = atoi(partes_instruccion[2]); // Tamaño a leer

    // Traducir dirección (MMU/TLB)
    uint32_t dir_fisica = traducir_direccion(dir_logica, pid);
    
    if (dir_fisica == -1) {
        log_error(cpu_log_debug, "PID: %d - Error en traducción de dirección: %x", pid, dir_logica);
        return;
    }

    // CACHE

    // Obtener número de página y marco
    uint32_t pagina = dir_fisica / config_paginacion.tam_pagina;
    uint32_t marco = dir_fisica / config_paginacion.tam_pagina;
    char* valor_leido = NULL;

    if (config_paginacion.cache_habilitada) {
        // Leer de caché
        valor_leido = cache_leer_pagina(pid, pagina, marco);
    } else {

        // Leer de memoria
        t_buffer* buffer = crear_buffer();
        cargar_uint32_buffer(buffer, pid);
        cargar_uint32_buffer(buffer, dir_fisica);
        cargar_uint32_buffer(buffer, tamanio);

        t_paquete* paquete = crear_paquete(OPCODE_READ, buffer);
        enviar_paquete(paquete, fd_memoria);
        destruir_paquete(paquete);

        // Recibir respuesta
        t_paquete* respuesta = recibir_paquete(fd_memoria);
        if (respuesta == NULL || respuesta->codigo_operacion != OPCODE_VALOR_MEMORIA) {
            if (respuesta) destruir_paquete(respuesta);
            log_error(cpu_log_debug, "PID: %d - Error al leer de memoria", pid);
            return;
        }

        valor_leido = extraer_string_buffer(respuesta->buffer);
        destruir_paquete(respuesta);
    }

    // Log obligatorio 
    log_info(cpu_log, "## PID: %d - Ejecutando: READ - Dirección Física: %x - Tamaño: %d - Valor: %s",
            pid, dir_fisica, tamanio, valor_leido);
    
    //dice q tmb lo imprime por pantalla así q por las dudas lo pongo
    printf("PID %d - Valor leído: %s\n", pid, valor_leido);

    // Liberar recursos y actualizar estado
    free(valor_leido);
}

void ejecutar_GOTO(uint32_t pid, char** partes_instruccion) {
    
      // Validar parámetros
    if (!validar_parametros("GOTO", partes_instruccion, 1, pid)) return; 

    // Parsear el nuevo PC como entero
    uint32_t nuevo_pc = atoi(partes_instruccion[1]);

    // Log obligatorio
    log_info(cpu_log, "## PID: %d - Ejecutando: GOTO - Nuevo PC: %d", pid, nuevo_pc);

    // Actualizar el PC 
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
    t_motivo_devolucion motivo; // Valor por defecto
    t_buffer* buffer = crear_buffer();

    if (strcmp(syscall, "IO") == 0) {
        motivo = INTERRUPCION_IO;
        manejar_syscall_IO(buffer, pid, partes_instruccion);
    }
    else if (strcmp(syscall, "INIT_PROC") == 0) {
        motivo = SYS_INIT_PROC;
        manejar_syscall_INIT_PROC(buffer, pid, partes_instruccion);
    }
    else if (strcmp(syscall, "DUMP_MEMORY") == 0) {
        motivo = SYS_DUMP_MEMORY;
        manejar_syscall_DUMP_MEMORY(buffer, pid);
    }
    else if (strcmp(syscall, "EXIT") == 0) {
        motivo = FIN_PROCESO;
        manejar_syscall_EXIT(buffer, pid);
    }

   return motivo;
}

void manejar_syscall_IO(t_buffer* buffer, uint32_t pid, char** partes_instruccion) {

    if (!validar_parametros("IO", partes_instruccion, 2, pid)) return;

    pthread_mutex_lock(&contexto_actual.mutex);
    contexto_actual.dispositivo = strdup(partes_instruccion[1]);
    contexto_actual.tiempo_io = atoi(partes_instruccion[2]);
    pthread_mutex_unlock(&contexto_actual.mutex);
   
}

void manejar_syscall_INIT_PROC(t_buffer* buffer, uint32_t pid, char** partes_instruccion) {
    
    if (!validar_parametros("INIT_PROC", partes_instruccion, 2, pid)) return;

    pthread_mutex_lock(&contexto_actual.mutex);
    contexto_actual.nombre_archivo = strdup(partes_instruccion[1]);
    contexto_actual.tamanio = atoi(partes_instruccion[2]);
    pthread_mutex_unlock(&contexto_actual.mutex);
}

void manejar_syscall_DUMP_MEMORY(t_buffer* buffer, uint32_t pid){
    if(config_paginacion.cache_habilitada) {
        cache_actualizar_memoria(pid);
    }
}

void manejar_syscall_EXIT(t_buffer* buffer, uint32_t pid){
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
    
    int parametros_recibidos = contar_parametros(partes_instruccion) - 1; // Restamos la instrucción misma
    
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
    //cuando sea NULL va a ser el \0 y no lo voy a contar
    while (partes_instruccion[contador] != NULL) { 
        contador++;
    }
    return contador;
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
