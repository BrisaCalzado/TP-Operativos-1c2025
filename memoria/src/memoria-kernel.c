#include <memoria-kernel.h>

void* atender_memoria_kernel(int fd_kernel) {
    
    // SOLO un mensaje por conexión (conexión efímera)
    t_paquete* paquete = recibir_paquete(fd_kernel);
    if (!paquete) {
        close(fd_kernel);
        return NULL;
    }
    log_info(memoria_log_debug, "reconocio paquete de kernel"); 
    // Procesar el pedido (INICIAR_PROCESO, FINALIZAR_PROCESO, etc.)
    switch (paquete->codigo_operacion) {
        case INICIAR_PROCESO: { 
                    log_info(memoria_log_debug, "reconocio inic proc"); 
          atender_kernel_iniciar_proceso(fd_kernel, paquete);
          close(fd_kernel);
          break;
        }

        /* case SUSPENDER_PROCESO: {
            // --- SUSPENSIÓN DE PROCESO ---
            uint32_t pid = extraer_uint32_buffer(paquete->buffer);
            log_info(memoria_log, "Solicitada suspensión de PID: %d", pid);

            if (suspender_proceso(pid)) { // Debe guardar en swap lo necesario y liberar RAM
                enviar_respuesta_simple(fd, RESPUESTA_SUSPENDER_PROCESO, 1);
            } else {
                enviar_respuesta_simple(fd, RESPUESTA_SUSPENDER_PROCESO, 0);
            }
            break;
        }

        case DESUSPENDER_PROCESO: {
            // --- DES-SUSPENSIÓN DE PROCESO ---
            uint32_t pid = extraer_uint32_buffer(paquete->buffer);
            log_info(memoria_log, "Solicitada des-suspensión de PID: %d", pid);

            if (desuspender_proceso(pid)) { // Lee de swap, reserva, actualiza estructuras
                enviar_respuesta_simple(fd, RESPUESTA_DESUSPENDER_PROCESO, 1);
            } else {
                enviar_respuesta_simple(fd, RESPUESTA_DESUSPENDER_PROCESO, 0);
            }
            break;
        } */

        case FINALIZAR_PROCESO: {
            // --- FINALIZACIÓN DE PROCESO ---
            uint32_t pid = extraer_uint32_buffer(paquete->buffer);
            log_info(memoria_log, "Solicitud de finalización para PID: %d", pid);

            /* if (finalizar_proceso_en_memoria(pid)) { // Libera RAM, libera swap, loguea métricas
                enviar_respuesta_simple(fd_kernel, RESPUESTA_FIN_PROCESO, 1);
                log_metricas_proceso(pid); // Obligatorio 
            }  else { */
                enviar_respuesta_simple(fd_kernel, RESPUESTA_FIN_PROCESO, 0);
            //}
            break;
        }

        /* case ACCESO_TABLA_PAGINAS: {
            // --- ACCESO A TABLA DE PÁGINAS ---
            // Recibir datos que necesites (ej: pid, nro tabla, nivel, etc)
            // Simular retardo y métricas por cada nivel accedido
            // Buscar el marco y responder con el número de marco
            enviar_respuesta_simple(fd, RESPUESTA_TABLA_PAGINAS, ejemplo 0);
            break;
        }

        case LECTURA_ESPACIO_USUARIO: {
            // --- LECTURA EN MEMORIA DE USUARIO ---
            // Recibir pid, dirección física, tamaño, etc.
            // Buscar y devolver el valor leído en una respuesta
            // enviar_buffer_lectura(fd, datos_leidos, tamaño);
            break;
        }

        case ESCRITURA_ESPACIO_USUARIO: {
            // --- ESCRITURA EN MEMORIA DE USUARIO ---
            // Recibir pid, dirección física, datos a escribir, tamaño.
            // Realizar la escritura y responder OK/FAIL
            enviar_respuesta_simple(fd, RESPUESTA_ESCRITURA_USUARIO, 1);
            break;
        }

        case LEER_PAGINA_COMPLETA: {
            // --- LECTURA DE PÁGINA COMPLETA ---
            // Recibir pid y dirección física de la página
            // Leer la página y enviar el buffer completo
            // enviar_buffer_pagina(fd, buffer_pagina, TAM_PAGINA);
            break;
        }

        case ACTUALIZAR_PAGINA_COMPLETA: {
            // --- ACTUALIZAR PÁGINA COMPLETA ---
            // Recibir pid, dirección física, datos nuevos
            // Sobrescribir la página y responder OK
            enviar_respuesta_simple(fd, RESPUESTA_ACTUALIZAR_PAGINA, 1);
            break;
        }

        case MEMORY_DUMP: {
            // --- MEMORY DUMP ---
            uint32_t pid = extraer_uint32_buffer(paquete->buffer);
            log_info(memoria_log, "Memory dump solicitado para PID: %d", pid);
            if (generar_memory_dump(pid)) {
                enviar_respuesta_simple(fd, RESPUESTA_MEMORY_DUMP, 1);
            } else {
                enviar_respuesta_simple(fd, RESPUESTA_MEMORY_DUMP, 0);
            }
            break;
        } */

        default:
        log_warning(memoria_log, "Código de operación no reconocido: %d", paquete->codigo_operacion);
        break;
    }

    destruir_paquete(paquete);
    close(fd_kernel);
    return NULL;
}

void atender_kernel_iniciar_proceso(int fd, t_paquete* paquete) {
    uint32_t pid = extraer_uint32_buffer(paquete->buffer);
    uint32_t tamanio = extraer_uint32_buffer(paquete->buffer);

    log_info(memoria_log, "Solicitud de inicio para PID: %d (Tamaño: %d)", pid, tamanio);

    // Chequear si hay espacio suficiente
    if (!hay_espacio(tamanio)) {
        log_info(memoria_log_debug, "no hay espacio"); 
        enviar_respuesta_simple(fd, RESPUESTA_INICIO_PROCESO, 0);
        return;
    }

    // Reservar estructuras administrativas
    t_proceso_memoria* nuevo_proceso = malloc(sizeof(t_proceso_memoria));
    if (nuevo_proceso == NULL) {
    log_error(memoria_log_debug, "Error al reservar memoria para el proceso.");
    enviar_respuesta_simple(fd, RESPUESTA_INICIO_PROCESO, 0);
    return;
}
    nuevo_proceso->pid = pid;
    nuevo_proceso->tamanio = tamanio;
    

    // Crear tablas de páginas multinivel
    nuevo_proceso->tabla_raiz = crear_tabla_pagina_nivel(0, CANTIDAD_NIVELES);

    // Cargar instrucciones desde archivo de pseudocódigo
    char path_pseudocodigo[256];
    snprintf(path_pseudocodigo, sizeof(path_pseudocodigo), "%s/%d.pseudocodigo", PATH_INSTRUCCIONES, pid);
    ///////cargar_instrucciones(memoria_global, pid, path_pseudocodigo);

    // Inicializar métricas y otros campos 

    // Agregar a la lista global no me andan los muteeex
    //pthread_mutex_lock(memoria_global->mutex);
    list_add(memoria_global->procesos, nuevo_proceso);
    //pthread_mutex_unlock(memoria_global->mutex);

    log_info(memoria_log, "## PID: %d - Proceso Creado - Tamaño: %d", pid, tamanio);
    enviar_respuesta_simple(fd, RESPUESTA_INICIO_PROCESO, 1);
}










/* void enviar_buffer_lectura(int fd, void* datos, size_t tamanio) {
    t_buffer* buffer = crear_buffer();
    buffer->size = tamanio;
    buffer->stream = malloc(tamanio);
    memcpy(buffer->stream, datos, tamanio);
    t_paquete* respuesta = crear_paquete(RESPUESTA_LECTURA_USUARIO, buffer);
    enviar_paquete(respuesta, fd);
    destruir_paquete(respuesta); */
