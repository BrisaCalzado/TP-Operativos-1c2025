#include <cpu-ciclo-instruccion.h>
#include <cpu-MMU.h>

void ciclo_de_instruccion() {
    while(1) {
        // Verificar si hay proceso en ejecución
        pthread_mutex_lock(&contexto_actual.mutex);
        bool ejecutando = contexto_actual.ejecutando;
        pthread_mutex_unlock(&contexto_actual.mutex);

        if(!ejecutando) {
            usleep(1000);
            continue;
        }

        // 1. FETCH
        uint32_t pid, pc;
        pthread_mutex_lock(&contexto_actual.mutex);
        pid = contexto_actual.pid;
        pc = contexto_actual.pc;
        pthread_mutex_unlock(&contexto_actual.mutex);

        char* instruccion = fetch(pid, pc);
        if(instruccion == NULL) {
            log_error(cpu_log, "PID: %d - Error al obtener instrucción en PC: %d", pid, pc);
            ejecutando_cambia_FALSE();
            continue;
        }

        log_info(cpu_log, "## PID: %d - FETCH - Program Counter: %d", pid, pc);

        // 2. DECODE  -- EN EL PROX CHECKPOINT HAY QUE AGREGAR LO DE TRADUCCION (MMU Y TLB)
        char** partes = string_split(instruccion, " "); //Divide la instrucción (ej. "WRITE 8 Hola") en partes: ["WRITE", "8", "Hola", NULL]
        if(partes == NULL || partes[0] == NULL) {
            log_error(cpu_log, "PID: %d - Instrucción inválida: %s", pid, instruccion);
            free(instruccion);
            ejecutando_cambia_FALSE();
            continue;
        }

        // 3. EXECUTE
        execute(partes);

        // Liberar recursos
        free(instruccion);
        string_array_free(partes);  //REVISAR XQ TIRA UN WARNING 

        // 4. CHECK INTERRUPT
        pthread_mutex_lock(&mutex_interrupcion);
        if(interrupcion_recibida) {
            log_info(cpu_log, "## Llega interrupción al puerto Interrupt");
            enviar_interrupcion_al_kernel();
            interrupcion_recibida = false;
            ejecutando_cambia_FALSE();
        }
        pthread_mutex_unlock(&mutex_interrupcion);
        // NOTA: LO DE interrupcion_recibida SE MANEJA BIEN EN EL CHECKPOINT 3
    }
}

char* fetch(uint32_t pid, uint32_t pc) {
    // Crear y enviar solicitud a memoria
    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pid);
    cargar_uint32_buffer(buffer, pc);
    
    t_paquete* paquete = crear_paquete(OPCODE_OBTENER_INSTRUCCION, buffer);
    enviar_paquete(paquete, fd_memoria);
    destruir_paquete(paquete);

    // Esperar respuesta de memoria
    t_paquete* respuesta = recibir_paquete(fd_memoria);
    if (respuesta == NULL) {
        return NULL;
    }

    if (respuesta->codigo_operacion != OPCODE_INSTRUCCION) {
        destruir_paquete(respuesta);
        return NULL;
    }

    char* instruccion = extraer_string_buffer(respuesta->buffer);
    destruir_paquete(respuesta);

    log_info(cpu_log, "### PID: %d - Obtener instrucción: %d - Instrucción: %s", pid, pc, instruccion);

    return instruccion;
}

void string_array_free(char** array) {
    if (array == NULL) return;
    
    for(int i = 0; array[i] != NULL; i++) {
        free(array[i]);
    }
    free(array);
}

void enviar_interrupcion_al_kernel() {
    t_buffer* buffer = crear_buffer();
    
    // Cargar los datos necesarios para la respuesta
    cargar_uint32_buffer(buffer, contexto_actual.pid);      // PID del proceso
    cargar_uint32_buffer(buffer, contexto_actual.pc);       // PC actualizado
    cargar_uint32_buffer(buffer, INTERRUPCION_SRT);         // Motivo (para SJF con desalojo)
    
    t_paquete* paquete = crear_paquete(RESPUESTA_DISPATCH, buffer);
    enviar_paquete(paquete, fd_kernel_interrupt);
    destruir_paquete(paquete);
    
    log_info(cpu_log, "## PID: %d - Desalojado por interrupción - PC: %d - Motivo: %d", contexto_actual.pid, contexto_actual.pc, INTERRUPCION_SRT);
}


void execute(char** partes_instruccion) {
    char* operacion = partes_instruccion[0];
    uint32_t pid = contexto_actual.pid;

    // NOOP
    if (strcmp(operacion, "NOOP") == 0) {
        ejecutar_NOOP(pid);   
    }
    else if (strcmp(operacion, "WRITE") == 0) {
        ejecutar_WRITE(pid, partes_instruccion);
    }/*
    else if (strcmp(operacion, "READ") == 0) {
        ejecutar_READ(pid, partes_instruccion);
    }
    else if (strcmp(operacion, "GOTO") == 0) {
        ejecutar_GOTO(pid, partes_instruccion);
    }
    else if (es_syscall(operacion)) {
        manejar_syscall(pid, partes_instruccion);
    }*/
    else {
        log_error(cpu_log, "PID: %d - Instrucción desconocida: %s", pid, operacion);
    }

}

void ejecutar_NOOP(uint32_t pid){
    log_info(cpu_log, "## PID: %d - Ejecutando: NOOP", pid); //Log obligatorio
    // Simular tiempo de ciclo (usando retardo de configuración)
    usleep(RETARDO_CACHE * 1000);  // Convertir ms a microsegundos
    incrementar_PC(); // Incrementar el PC (program counter)
}

void ejecutar_WRITE(uint32_t pid, char** partes_instruccion){

    // Parsear parámetros (convertirlos a tipo de dato que necesito)
    uint32_t dir_logica = strtol(partes_instruccion[1], NULL, 16); // Hexadecimal
    char* dato = partes_instruccion[2]; // "HolaMundo"

    // Traducción de dirección (MMU/TLB)
    uint32_t dir_fisica = traducir_direccion(dir_logica, pid);
    
    if (dir_fisica == -1) {
        log_error(cpu_log, "PID: %d - Error en traducción de dirección: %d", pid, dir_logica);
        return;
    } //manejo de errores con la direccion
    
    //acá creo que va algo del caché pero lo miro después

    // Preparar paquete para memoria
    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, dir_fisica); // Dirección física
    cargar_string_buffer(buffer, dato); // Dato a escribir

    // Enviar a memoria
    t_paquete* paquete = crear_paquete(OPCODE_WRITE, buffer);
    enviar_paquete(paquete, fd_memoria);
    destruir_paquete(paquete);

    // 5. Log obligatorio
    log_info(cpu_log, "## PID: %d - Ejecutando: WRITE - Dirección Física: %d - Valor: %s", 
            pid, dir_fisica, dato);

    incrementar_PC(); //Incrementar Program Counter
}


//Monitores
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