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
        
      log_debug(memoria_log_debug, "Esperando operación de CPU (fd=%d)", fd_cpu);
      t_paquete* paquete = recibir_paquete(fd_cpu);
      if (!paquete) {
      log_error(memoria_log, "Desconexion de CPU o error en recibir_paquete");
      //op_code cod_op = recibir_operacion(cliente_fd);
      break;}
      log_debug(memoria_log_debug, "Recibido paquete de CPU (fd=%d)", fd_cpu);

      switch (paquete->codigo_operacion) {
        case OPCODE_OBTENER_CONFIG_PAG: {
        log_info(memoria_log, "Recibida solicitud de config_pag");
        //preparamos el paquete con la config_pag
                t_buffer* buffer = crear_buffer();
                cargar_uint32_buffer(buffer, TAM_PAGINA);
                cargar_uint32_buffer(buffer, CANTIDAD_NIVELES);
                cargar_uint32_buffer(buffer, ENTRADAS_POR_TABLA);
                t_paquete* paquete = crear_paquete(OPCODE_OBTENER_CONFIG_PAG, buffer);
                enviar_paquete(paquete, fd_cpu);

                log_debug(memoria_log_debug, "paquete con el config_pag enviado a cpu");
                destruir_paquete(paquete); // agregado hasta acà
        break;
      }
      //Acceso a tabla de Paginas
        case OPCODE_OBTENER_MARCO:{
          log_debug(memoria_log_debug, "opcode obtener marco recibido");
          log_debug(memoria_log_debug, "Tamaño de buffer recibido: %d, opcode: %d", paquete->buffer->size, paquete->codigo_operacion);

          uint32_t pid = extraer_uint32_buffer(paquete->buffer);
          uint32_t  indices[CANTIDAD_NIVELES];

          for (int i = 0; i < CANTIDAD_NIVELES; i++) {
          indices[i] = extraer_uint32_buffer(paquete->buffer);
          }

          t_tabla_pagina* tabla_raiz = buscar_tabla_raiz(pid);
          int frame = obtener_frame_multinivel(tabla_raiz, indices, pid);

          enviar_respuesta_frame(fd_cpu, frame);

          destruir_paquete(paquete);
        break;
        }
        case OPCODE_OBTENER_INSTRUCCION: {
        log_debug(memoria_log_debug, "opcode obtener instruccion recibido");
    
        //log_debug(memoria_log_debug, "Tamaño de buffer recibido: %d, opcode: %d", paquete->buffer->size, paquete->codigo_operacion);
        uint32_t pid = extraer_uint32_buffer(paquete->buffer);
        uint32_t pc  = extraer_uint32_buffer(paquete->buffer);
        log_debug(memoria_log_debug, "saque los pid %d y pc %d", pid, pc);

        t_proceso_memoria* proceso = buscar_proceso(pid);
        char* instruccion = NULL;

        if (proceso && pc < proceso->cantidad_instrucciones) {
            instruccion = proceso->instrucciones[pc];
        } else {
            instruccion = strdup(""); // O devuelve NULL, según protocolo
        }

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
        
        log_info(memoria_log_debug, "opcode LEER_PAGINA recibido");

        // Recibir buffer de paquete
        t_paquete* paq = recibir_paquete(fd_cpu);
        if(!paq) {
            log_error(memoria_log_debug, "No se pudo recibir paquete de CPU");
            break;
        }
        uint32_t pid = extraer_uint32_buffer(paq->buffer);
        uint32_t dir_fisica = extraer_uint32_buffer(paq->buffer);
        uint32_t tamanio = extraer_uint32_buffer(paq->buffer);
        destruir_paquete(paq);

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

        // Enviar el contenido de la página como buffer string
        t_buffer* buffer = crear_buffer();
        cargar_string_buffer(buffer, contenido);
        t_paquete* respuesta = crear_paquete(OPCODE_VALOR_PAGINA, buffer);
        enviar_paquete(respuesta, fd_cpu);
        destruir_paquete(respuesta);
        free(contenido);
        break;
    }

       /*  case OPCODE_LEER_MEMORIA: { 
            t_paquete* paquete = recibir_paquete(fd_cpu);
            uint32_t pid = extraer_uint32_buffer(paquete->buffer);
            uint32_t dir_fisica = extraer_uint32_buffer(paquete->buffer);
            uint32_t tamanio = extraer_uint32_buffer(paquete->buffer);

            void* datos = leer_memoria_usuario(pid, dir_fisica, tamanio);
            t_buffer* buffer_resp = crear_buffer();
            cargar_stream_buffer(buffer_resp, datos, tamanio);
            t_paquete* paquete_resp = crear_paquete(RESPUESTA_READ, buffer_resp);
            enviar_paquete(paquete_resp, fd_cpu);
            destruir_paquete(paquete_resp);
            destruir_paquete(paquete);
            free(datos);
            break;
        }

        // 4. Escribir en espacio de usuario (memoria principal)
        case OPCODE_WRITE: {
            t_paquete* paquete = recibir_paquete(fd_cpu);
            uint32_t pid = extraer_uint32_buffer(paquete->buffer);
            uint32_t dir_fisica = extraer_uint32_buffer(paquete->buffer);
            uint32_t tamanio = extraer_uint32_buffer(paquete->buffer);
            void* datos = extraer_stream_buffer(paquete->buffer, tamanio);

            bool ok = escribir_memoria_usuario(pid, dir_fisica, datos, tamanio);
            t_buffer* buffer_resp = crear_buffer();
            cargar_int_buffer(buffer_resp, ok ? 1 : 0);
            t_paquete* paquete_resp = crear_paquete(RESPUESTA_WRITE, buffer_resp);
            enviar_paquete(paquete_resp, fd_cpu);
            destruir_paquete(paquete_resp);
            destruir_paquete(paquete);
            free(datos);
            break;
        }

        // 5. Leer página completa
        case OPCODE_LEER_PAGINA: {
            t_paquete* paquete = recibir_paquete(fd_cpu);
            uint32_t pid = extraer_uint32_buffer(paquete->buffer);
            uint32_t dir_fisica = extraer_uint32_buffer(paquete->buffer);

            void* pagina = leer_pagina_completa(pid, dir_fisica);
            t_buffer* buffer_resp = crear_buffer();
            cargar_stream_buffer(buffer_resp, pagina, TAM_PAGINA);
            t_paquete* paquete_resp = crear_paquete(RESPUESTA_READ_PAGINA_COMPLETA, buffer_resp);
            enviar_paquete(paquete_resp, fd_cpu);
            destruir_paquete(paquete_resp);
            destruir_paquete(paquete);
            free(pagina);
            break;
        }

        // 6. Actualizar página completa
        case OPCODE_ACTUALIZAR_PAGINA: {
            t_paquete* paquete = recibir_paquete(fd_cpu);
            uint32_t pid = extraer_uint32_buffer(paquete->buffer);
            uint32_t dir_fisica = extraer_uint32_buffer(paquete->buffer);
            void* datos = extraer_stream_buffer(paquete->buffer, TAM_PAGINA);

            bool ok = escribir_pagina_completa(pid, dir_fisica, datos);
            t_buffer* buffer_resp = crear_buffer();
            cargar_int_buffer(buffer_resp, ok ? 1 : 0);
            t_paquete* paquete_resp = crear_paquete(OPCODE_OBTENER_MARCO_RESPUESTA, buffer_resp);
            enviar_paquete(paquete_resp, fd_cpu);
            destruir_paquete(paquete_resp);
            destruir_paquete(paquete);
            free(datos);
            break;
        } */
      /*t_paquete* paq = recibir_paquete(fd_cpu); // prueba 233
      //aparece en consola[ERROR] Al intentar extraer contenido de un t_buffer vacío
      uint32_t pid = extraer_uint32_buffer(paq->buffer);
      uint32_t pc = extraer_uint32_buffer(paq->buffer);

      log_info(memoria_log_debug, "obtener instrucciòn para PID: %d (PC: %d)", pid, pc);*/
      /*  break;
      case SOLICITUD_READ: {
                t_paquete* paquete = crear_paquete(0);
                recv(fd_cpu, &(paquete->buffer->size), sizeof(int), 0);
                paquete->buffer->stream = malloc(paquete->buffer->size);
                recv(fd_cpu, paquete->buffer->stream, paquete->buffer->size, 0);
                
                int pid, dir_fisica, tamanio;
                int offset = 0;
                memcpy(&pid, paquete->buffer->stream + offset, sizeof(int));
                offset += sizeof(int);
                memcpy(&dir_fisica, paquete->buffer->stream + offset, sizeof(int));
                offset += sizeof(int);
                memcpy(&tamanio, paquete->buffer->stream + offset, sizeof(int));
                
                // Mock: preparar datos de respuesta
                void* datos = malloc(tamanio);
                memset(datos, 0xAA, tamanio);
                
                t_paquete* respuesta = crear_paquete(HANDSHAKE_OK);
                agregar_a_paquete(respuesta, &tamanio, sizeof(int));
                agregar_a_paquete(respuesta, datos, tamanio);
                
                log_info(logger, "## PID: %d - Lectura - Dir. Física: %d - Tamaño: %d", 
                        pid, dir_fisica, tamanio);
                
                enviar_paquete(respuesta, fd_cpu);
                free(datos);
                eliminar_paquete(paquete);
                break;
            }
            case SOLICITUD_WRITE: {
                int pid, dir_fisica, tamanio; //con llaves por las variables locales
                recv(fd_cpu, &pid, sizeof(int), 0);
                recv(fd_cpu, &dir_fisica, sizeof(int), 0);
                recv(fd_cpu, &tamanio, sizeof(int), 0);
                
                // Recibir datos
                void* datos = malloc(tamanio);
                recv(fd_cpu, datos, tamanio, 0);
                
                log_info(logger, "## PID: %d - Escritura - Dir. Física: %d - Tamaño: %d", 
                        pid, dir_fisica, tamanio);
                free(datos);
                
                enviar_header(HANDSHAKE_OK, fd_cpu);
                break;
            }*/
        //
      

      default:
        log_warning(memoria_log_debug,"Operacion desconocida de CPU %d",paquete->codigo_operacion );
        break;
      }
      
    }
    return NULL;
}

//---------------2. OBTENER MARCO


// Acceso multinivel + métricas + retardo
int obtener_frame_multinivel(t_tabla_pagina* tabla_raiz, uint32_t* indices, uint32_t pid) {
    t_tabla_pagina* actual = tabla_raiz;
    if (!actual) return -1;
    for (int nivel = 0; nivel < CANTIDAD_NIVELES; nivel++) {
        contar_metricas_acceso_tabla(pid); // suma uno por cada nivel
        if (RETARDO_MEMORIA > 0) usleep(RETARDO_MEMORIA * 1000);

        uint32_t idx = indices[nivel];

        if (nivel == CANTIDAD_NIVELES - 1) {
            t_entrada_tabla_paginas* entrada = &actual->entradas[idx];
            if (entrada->presente && entrada->frame >= 0)
                return entrada->frame;
            else
                return -1; // Página no presente
        } else {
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
    proceso->accesos_tabla_paginas++; // suponiendo que tenés un array por nivel en la estructura del proceso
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
    if(dir_fisica % TAM_PAGINA != 0) {log_error(memoria_log_debug, "Dirección física no alineada a página"); return false; }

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