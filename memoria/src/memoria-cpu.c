#include <memoria-cpu.h>
    
void* atender_memoria_cpu(int fd_cpu, t_paquete* handshake) {
    if (!handshake || handshake->codigo_operacion != HANDSHAKE_CPU) {
        log_error(memoria_log_debug, "Error de handshake con CPU (Dispatch)");
        if (handshake) destruir_paquete(handshake);
        close(fd_cpu);
        return NULL;
    }

    int id_cpu = extraer_int_buffer(handshake->buffer);
    log_debug(memoria_log_debug, "Handshake CPU recibido (Dispatch): id_cpu=%d", id_cpu);
    destruir_paquete(handshake); 

  bool control_key = 1;
  
  while (control_key) {
      t_paquete* paquete = recibir_paquete(fd_cpu);
      if (!paquete) {
      log_error(memoria_log_debug, "Desconexion de CPU o error en recibir_paquete");
      
      break;}

      switch (paquete->codigo_operacion) {
        case OPCODE_OBTENER_CONFIG_PAG: {
            log_debug(memoria_log_debug, "Recibida solicitud de config_pag");
       
            t_buffer* buffer = crear_buffer();
            cargar_uint32_buffer(buffer, TAM_PAGINA);
            cargar_uint32_buffer(buffer, CANTIDAD_NIVELES);
            cargar_uint32_buffer(buffer, ENTRADAS_POR_TABLA);
            t_paquete* paquete = crear_paquete(OPCODE_OBTENER_CONFIG_PAG, buffer);
            usleep(RETARDO_MEMORIA * 1000);
            enviar_paquete(paquete, fd_cpu);

            log_debug(memoria_log_debug, "paquete con el config_pag enviado a cpu");
            destruir_paquete(paquete);
        break;
      }
      //Acceso a tabla de Paginas
        case OPCODE_OBTENER_MARCO:{
        
          uint32_t pid = extraer_uint32_buffer(paquete->buffer);
          uint32_t  indices[CANTIDAD_NIVELES];
          log_debug(memoria_log_debug, "opcode obtener marco recibido PID %d", pid);

          for (int i = 0; i < CANTIDAD_NIVELES; i++) {
          indices[i] = extraer_uint32_buffer(paquete->buffer);
          }

          t_tabla_pagina* tabla_raiz = buscar_tabla_raiz(pid);
          int frame = obtener_frame_multinivel(tabla_raiz, indices, pid);

          enviar_respuesta_frame(fd_cpu, frame);
          log_debug(memoria_log_debug, "frame %d mandado a PID %d", frame,pid);
          destruir_paquete(paquete);
        break;
        }

        case OPCODE_OBTENER_INSTRUCCION: {
        
        log_debug(memoria_log_debug, "opcode obtener instruccion recibido");
    
        uint32_t pid = extraer_uint32_buffer(paquete->buffer);
        uint32_t pc  = extraer_uint32_buffer(paquete->buffer);

        t_proceso_memoria* proceso = buscar_proceso(pid);
        char* instruccion = NULL;

        if (proceso && pc < proceso->cantidad_instrucciones) {
            instruccion = proceso->instrucciones[pc];
            proceso->instrucciones_solicitadas++;
        } else {
            instruccion = strdup(""); // O devuelve NULL, según protocolo
        }
        usleep(RETARDO_MEMORIA * 1000);
         // LOG OBLIGATORIO:
        log_info(memoria_log, "## PID: %d - Obtener instrucción: %d - Instrucción: %s", pid, pc, instruccion);

        t_buffer* buffer = crear_buffer();
        cargar_string_buffer(buffer, instruccion);
        t_paquete* respuesta = crear_paquete(OPCODE_INSTRUCCION, buffer);

        enviar_paquete(respuesta, fd_cpu);
        //log_debug(memoria_log_debug, "Envié respuesta a CPU: opcode=%d, tam=%d", respuesta->codigo_operacion, buffer->size);
        destruir_paquete(respuesta);
        destruir_paquete(paquete);
        break;
        }    
        case OPCODE_LEER_PAGINA: {
        

        uint32_t pid = extraer_uint32_buffer(paquete->buffer);
        uint32_t dir_fisica = extraer_uint32_buffer(paquete->buffer);
        uint32_t tamanio = extraer_uint32_buffer(paquete->buffer);
        destruir_paquete(paquete);
        
        log_debug(memoria_log_debug, "opcode LEER_PAGINA recibido PID %d", pid);

        // Validaciones
        if(tamanio != TAM_PAGINA) {
            log_error(memoria_log_debug, "Tamaño de página solicitado (%u) no coincide con tamaño configurado (%u)", tamanio, TAM_PAGINA);
            //enviar_respuesta_simple(fd_cpu, OPCODE_VALOR_PAGINA, 0); // Error
            break;
        }
        if(dir_fisica % TAM_PAGINA != 0) {
            log_error(memoria_log_debug, "Dirección física no alineada a página: %u", dir_fisica);
            //enviar_respuesta_simple(fd_cpu, OPCODE_VALOR_PAGINA, 0); // Error
            break;
        }

        // Leer la página completa
        char* contenido = malloc(TAM_PAGINA);
        if (!leer_pagina_completa(pid, dir_fisica, contenido)) {
            log_error(memoria_log_debug, "No se pudo leer página completa para PID %u en dir %u", pid, dir_fisica);
            free(contenido);
            //enviar_respuesta_simple(fd_cpu, OPCODE_VALOR_PAGINA, 0); // Error
            break;
        }

        // **Sumar métrica de lectura**
        t_proceso_memoria* proceso = buscar_proceso(pid);
        if (proceso) proceso->lecturas_mem++;


        usleep(RETARDO_MEMORIA * 1000);

        // Enviar el contenido de la página como buffer string
        t_buffer* buffer = crear_buffer();
        cargar_string_buffer(buffer, contenido);
        t_paquete* respuesta = crear_paquete(OPCODE_VALOR_PAGINA, buffer);
        enviar_paquete(respuesta, fd_cpu);
        destruir_paquete(respuesta);
        free(contenido);
        break;
    }
        case OPCODE_READ: {
        uint32_t pid = extraer_uint32_buffer(paquete->buffer);
        uint32_t dir_fisica = extraer_uint32_buffer(paquete->buffer);
        uint32_t tamanio = extraer_uint32_buffer(paquete->buffer);

        log_debug(memoria_log_debug, "opcode READ recibido PID %d", pid);
        pthread_mutex_lock(&memoria_global->mutex);

        // Validar que el rango esté dentro del espacio de usuario
        if (dir_fisica + tamanio > memoria_global->frames_totales * TAM_PAGINA) {
            log_error(memoria_log_debug, "READ fuera de rango! PID: %u", pid);
            pthread_mutex_unlock(&memoria_global->mutex);
            break;
        }

        char* contenido = malloc(tamanio + 1);
        memcpy(contenido, memoria_global->espacio_usuario + dir_fisica, tamanio);
        contenido[tamanio] = '\0';

        // Log obligatorio
        log_info(memoria_log, "## PID: %u - Lectura - Dir. Física: %u - Tamaño: %u", pid, dir_fisica, tamanio);

        t_proceso_memoria* proceso = buscar_proceso(pid);
        if (proceso) {
        proceso->lecturas_mem++;
        }

        pthread_mutex_unlock(&memoria_global->mutex);
        usleep(RETARDO_MEMORIA * 1000);
        // Enviar respuesta
        t_buffer* buffer = crear_buffer();
        cargar_string_buffer(buffer,contenido);
        t_paquete* respuesta = crear_paquete(OPCODE_VALOR_MEMORIA, buffer);
        enviar_paquete(respuesta, fd_cpu);
        destruir_paquete(respuesta);
        free(contenido);
        break;
    }
        case OPCODE_WRITE: {//////////////////////////

        uint32_t pid = extraer_uint32_buffer(paquete->buffer);
        uint32_t dir_fisica = extraer_uint32_buffer(paquete->buffer);
        char* dato = extraer_string_buffer(paquete->buffer);
        log_debug(memoria_log_debug, "WRITE - pid:%d dir_fisica:%d dato:%s", pid, dir_fisica, dato);
        log_debug(memoria_log_debug, "opcode WRITE recibido PID %d", pid);

        size_t tamanio = strlen(dato);

        t_proceso_memoria* proceso = buscar_proceso(pid);

        pthread_mutex_lock(&memoria_global->mutex);

        // Validar que el rango esté dentro del espacio de usuario
        if (!proceso || dir_fisica + tamanio > TAM_MEMORIA) {
        log_error(memoria_log_debug, "WRITE fuera de rango! PID: %u", pid);
        pthread_mutex_unlock(&memoria_global->mutex);
        free(dato);
        break;
        }

        log_debug(memoria_log_debug, "memcpy a offset %u, tamaño %zu, dato: %s", dir_fisica, tamanio, dato);
        // Escritura
        memcpy(memoria_global->espacio_usuario + dir_fisica, dato, tamanio);
        usleep(RETARDO_MEMORIA * 1000);

        // Log obligatorio
        log_info(memoria_log, "## PID: %u - Escritura - Dir. Física: %u - Tamaño: %zu", pid, dir_fisica, tamanio);

        //t_proceso_memoria* proceso = buscar_proceso(pid);
        if (proceso) {
        proceso->escrituras_mem++;
        }

        pthread_mutex_unlock(&memoria_global->mutex);
        free(dato);
        break;
    
    }

    case OPCODE_ACTUALIZAR_PAGINA: {
        // LOG CRUDO ANTES DE PARSEAR
        uint32_t* buffer_data = (uint32_t*)paquete->buffer->stream;
        log_warning(memoria_log_debug, 
        "[ACTUALIZAR_PAGINA][RAW] fd=%d, paquete=%p, buffer=%p, "
        "raw: pid=%u, dir_fisica=%u, (posibles bytes siguientes: %u...)", 

        fd_cpu, paquete, paquete->buffer->stream, 
        buffer_data[0], buffer_data[1], buffer_data[2]);

        uint32_t pid = extraer_uint32_buffer(paquete->buffer);
        uint32_t dir_fisica = extraer_uint32_buffer(paquete->buffer);
        uint32_t tamanio = 0;
        char* contenido = extraer_bytes_buffer(paquete->buffer, &tamanio);

        log_warning(memoria_log_debug, 
        "opcode ACTUALIZAR PAGINA RECIBIDO recibido PID %d, dir_fisica %u, tam %u", 
        pid, dir_fisica, tamanio);

        // Validación de proceso
        t_proceso_memoria* proceso = buscar_proceso(pid);
        if (!proceso) {
            log_error(memoria_log_debug, "ACTUALIZAR PAGINA para PID inexistente o suspendido: %u", pid);
            free(contenido);
            break;
        }

        if (dir_fisica % TAM_PAGINA != 0 || tamanio > TAM_PAGINA) {
            log_error(memoria_log_debug, "Actualización de página: dirección o tamaño inválido. PID %u", pid);
            free(contenido);
            break;
        }

        pthread_mutex_lock(&memoria_global->mutex);
        // Limpiar el marco antes de copiar
        memset(memoria_global->espacio_usuario + dir_fisica, 0, TAM_PAGINA);
        memcpy(memoria_global->espacio_usuario + dir_fisica, contenido, tamanio);
        pthread_mutex_unlock(&memoria_global->mutex);

        //Sumar métrica de escritura
        proceso->escrituras_mem++;

        usleep(RETARDO_MEMORIA * 1000);
        log_debug(memoria_log_debug, "## PID: %u - Actualizar página - Dir. Física: %u - Tamaño: %u", pid, dir_fisica, TAM_PAGINA);

        // Responder OK
        t_buffer* buffer = crear_buffer();
        cargar_string_buffer(buffer, "OK");
        t_paquete* respuesta = crear_paquete(RESPUESTA_ACTUALIZAR_PAGINA, buffer);
        enviar_paquete(respuesta, fd_cpu); 
        destruir_paquete(respuesta);
        free(contenido);
        break;
    }

      default:
        log_warning(memoria_log_debug,"Operacion desconocida de CPU: %d",paquete->codigo_operacion );
        break;
      }
      
    }
    return NULL;
}

//---------------2. OBTENER MARCO


// Acceso multinivel
int obtener_frame_multinivel(t_tabla_pagina* tabla_raiz, uint32_t* indices, uint32_t pid) {
    t_tabla_pagina* actual = tabla_raiz;
    if (!actual) return -1;
    for (int nivel = 0; nivel < CANTIDAD_NIVELES; nivel++) {
        contar_metricas_acceso_tabla(pid); // suma uno por cada nivel
        if (RETARDO_MEMORIA > 0) usleep(RETARDO_MEMORIA * 1000);

        uint32_t idx = indices[nivel];

        if (nivel == CANTIDAD_NIVELES - 1) {
            t_entrada_tabla_paginas* entrada = &actual->entradas[idx];
            if (entrada->presente && entrada->frame >= 0) {
            log_debug(memoria_log_debug, "PID %u - Acceso a página %d -> Frame: %d, Presente: %d",
          pid, idx, entrada->frame, entrada->presente);
                return entrada->frame;
            
            }else
                return -1; // Página no presente
        }else {
            if (!actual->entradas[idx].subtabla)
                return -1; // Tabla vacía
            actual = actual->entradas[idx].subtabla;
        }
    }
    return -1; // Por seguridad
}

void contar_metricas_acceso_tabla(uint32_t pid) {
    t_proceso_memoria* proceso = buscar_proceso(pid);
    if (!proceso) return;
    proceso->accesos_tabla_paginas++; 
}

void enviar_respuesta_frame(int fd_cpu, int frame) {
    t_buffer* buffer = crear_buffer();
    cargar_int_buffer(buffer, frame);
    t_paquete* paquete = crear_paquete(OPCODE_OBTENER_MARCO_RESPUESTA, buffer);
    enviar_paquete(paquete, fd_cpu);
    destruir_paquete(paquete);
}

bool leer_pagina_completa(uint32_t pid, uint32_t dir_fisica, char* buffer) {
    // Suponemos que espacio_usuario es un puntero global a la memoria física
    // Validar dirección
    if(dir_fisica % TAM_PAGINA != 0) {
        log_error(memoria_log_debug, "Dirección física no alineada a página");
        return false; }

    // Validar que el proceso existe (puedes agregar tu función buscar_proceso)
    t_proceso_memoria* proceso = buscar_proceso(pid);
    if (!proceso) {return false;} 

    // Validar que la dirección física esté dentro del rango
    if(dir_fisica + TAM_PAGINA > TAM_MEMORIA) {log_error(memoria_log_debug, "Dirección física fuera de rango"); return false;} 

    // Leer la página
    pthread_mutex_lock(&memoria_global->mutex);
    memcpy(buffer, memoria_global->espacio_usuario + dir_fisica, TAM_PAGINA);
    pthread_mutex_unlock(&memoria_global->mutex);
    return true;
}