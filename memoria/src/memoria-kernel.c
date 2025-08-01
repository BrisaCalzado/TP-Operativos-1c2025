#include <memoria-kernel.h>
#include "memoria-dump.h"

void* atender_memoria_kernel(int fd_kernel) {
    
    // SOLO un mensaje por conexión (conexión efímera)
    t_paquete* paquete = recibir_paquete(fd_kernel);
    if (!paquete) {
        close(fd_kernel);
        return NULL;
    }
    log_debug(memoria_log_debug, "reconocio paquete de kernel"); 
    // Procesar el pedido (INICIAR_PROCESO, FINALIZAR_PROCESO, etc.)
    switch (paquete->codigo_operacion) {
        case INICIAR_PROCESO: { 
            log_debug(memoria_log_debug, "reconocio inic proc"); 
            iniciar_proceso(fd_kernel, paquete);
            close(fd_kernel);
            break;
        }

        case SUSPENSION_PROCESO: {
            log_debug(memoria_log_debug, "reconocio susp proc"); 
        
            uint32_t pid = extraer_uint32_buffer(paquete->buffer);
            log_debug(memoria_log_debug, "Solicitada suspensión de PID: %d", pid);

            if (suspender_proceso(pid)) {
                enviar_respuesta_simple(fd_kernel, RESPUESTA_SUSPENSION, 1);
            } else {
                enviar_respuesta_simple(fd_kernel, RESPUESTA_SUSPENSION, 0);
            }
            break;
        }

        case DESUSPENDER_PROCESO: {
            uint32_t pid = extraer_uint32_buffer(paquete->buffer);
            log_debug(memoria_log_debug, "Solicitada des-suspensión de PID: %d", pid);

            if (desuspender_proceso(pid)) {
                enviar_respuesta_simple(fd_kernel, RESPUESTA_DESUSPENDER_PROCESO, 1);
            } else {
                enviar_respuesta_simple(fd_kernel, RESPUESTA_DESUSPENDER_PROCESO, 0);
            }
            break;
        }

        case FINALIZAR_PROCESO: {
            uint32_t pid = extraer_uint32_buffer(paquete->buffer);
            log_debug(memoria_log_debug, "Solicitud de finalización para PID: %d", pid);

            bool exito = finalizar_proceso_en_memoria(pid); // Libera RAM, libera swap, loguea métricas
            enviar_respuesta_simple(fd_kernel, RESPUESTA_FIN_PROCESO, exito ? 1 : 0);
            break;
        }

        case DUMP_MEMORY: {
            uint32_t pid = extraer_uint32_buffer(paquete->buffer);
            log_info(memoria_log, "## PID: %d - Memory Dump solicitado", pid); //obligatorio
            if (generar_memory_dump(pid)) {
                enviar_respuesta_simple(fd_kernel, DUMP_MEMORY_OK,1);
            } else {
                enviar_respuesta_simple(fd_kernel, DUMP_MEMORY_OK, 0);
            }
            break;
        } 

        default:
        log_warning(memoria_log_debug, "Código de operación no reconocido: %d", paquete->codigo_operacion);
        break;
    }

    destruir_paquete(paquete);
    close(fd_kernel);
    return NULL;
}

void iniciar_proceso(int fd, t_paquete* paquete) {
    uint32_t pid = extraer_uint32_buffer(paquete->buffer);
    uint32_t tamanio = extraer_uint32_buffer(paquete->buffer);
    char* nombre_archivo = extraer_string_buffer(paquete->buffer);
    
    log_debug(memoria_log_debug, "Solicitud de inicio ARCHIVO: %s ", nombre_archivo); 

    log_debug(memoria_log_debug, "Solicitud de inicio para PID: %d (Tamaño: %d)", pid, tamanio); 

    uint32_t cantidad_paginas = (tamanio + TAM_PAGINA - 1) / TAM_PAGINA;
    // Chequear si hay espacio suficiente
    if (!hay_espacio(tamanio)) {
        log_info(memoria_log_debug, "no hay espacio"); 
        enviar_respuesta_simple(fd, RESPUESTA_INICIO_PROCESO, 0);
        return;
    }

    // Reservar estructuras administrativas
    t_proceso_memoria* nuevo_proceso = malloc(sizeof(t_proceso_memoria));
    if (!nuevo_proceso) {
        log_error(memoria_log_debug, "Error al reservar memoria para el proceso.");
        enviar_respuesta_simple(fd, RESPUESTA_INICIO_PROCESO, 0);
        return;
    }
    nuevo_proceso->cantidad_paginas = cantidad_paginas;
    nuevo_proceso->pid = pid;
    nuevo_proceso->tamanio = tamanio;
    nuevo_proceso->subidas_mem_prin = 0;
    

    // Crear tablas de páginas multinivel
    nuevo_proceso->tabla_raiz = crear_tabla_pagina_nivel(0, CANTIDAD_NIVELES);
    // Asignar marcos físicos a cada página del proceso
    for (uint32_t pagina = 0; pagina < cantidad_paginas; pagina++) {
        int marco = asignar_frame_libre(pid,pagina); // busca en el  CUADRO DE FRMAES
        log_debug(memoria_log_debug, "PID: %u - Página %d asignada al frame %d", pid, pagina, marco);

        if (marco == -1) {
            log_error(memoria_log_debug, "No hay marcos libres al crear proceso PID %d", pid);
            // Podrías liberar recursos y avisar error
            enviar_respuesta_simple(fd, RESPUESTA_INICIO_PROCESO, 0);
            free(nuevo_proceso); // liberar lo que corresponda
            return;
        }
        t_entrada_tabla_paginas* entrada = buscar_o_crear_entrada_tabla(nuevo_proceso->tabla_raiz, pagina);
        entrada->frame = marco;
        entrada->presente = 1;
        inicializar_frame(marco); // poner en cero el marco físico
        log_debug(memoria_log_debug, "PID %u - Entrada obtenida para página %d -> %p", pid, pagina, (void*)entrada);
        log_debug(memoria_log_debug, "PID %u - Entrada[%d] -> frame: %d, presente: %d",
          pid, pagina, entrada->frame, entrada->presente);
    }

    if (nuevo_proceso->cantidad_paginas > 0)
    nuevo_proceso->subidas_mem_prin++;

    // Inicializar métricas
    nuevo_proceso->accesos_tabla_paginas = 0;
    nuevo_proceso->instrucciones_solicitadas = 0;
    nuevo_proceso->bajadas_swap = 0;
    nuevo_proceso->lecturas_mem = 0;
    nuevo_proceso->escrituras_mem = 0;

    // Cargar instrucciones desde archivo de pseudocódigo
    char path_pseudocodigo[256];
    snprintf(path_pseudocodigo, sizeof(path_pseudocodigo), "%s/%s.pseudocodigo", PATH_INSTRUCCIONES, nombre_archivo);
    cargar_instrucciones(nuevo_proceso, path_pseudocodigo);
    free(nombre_archivo);

    pthread_mutex_lock(&memoria_global->mutex_procesos);
    list_add(memoria_global->procesos, nuevo_proceso);
    pthread_mutex_unlock(&memoria_global->mutex_procesos);

    log_info(memoria_log, "## PID: %d - Proceso Creado - Tamaño: %d", pid, tamanio); //obligatorio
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
