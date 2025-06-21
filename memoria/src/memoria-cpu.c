#include <memoria-cpu.h>

/*void* atender_memoria_cpu(int fd_cpu) {
    t_paquete* handshake = recibir_paquete(fd_cpu);
    if (!handshake || handshake->codigo_operacion != HANDSHAKE_CPU) {
        log_error(memoria_log, "Error de handshake con CPU (Dispatch)");
        if (handshake) destruir_paquete(handshake);
        close(fd_cpu);
        return NULL;
    }
    int id_cpu = extraer_int_buffer(handshake->buffer);
    log_info(memoria_log, "Handshake CPU recibido (Dispatch): id_cpu=%d", id_cpu);
    destruir_paquete(handshake);*/
    
    void* atender_memoria_cpu(int fd_cpu, t_paquete* handshake) {
    if (!handshake || handshake->codigo_operacion != HANDSHAKE_CPU) {
        log_error(memoria_log, "Error de handshake con CPU (Dispatch)");
        if (handshake) destruir_paquete(handshake);
        close(fd_cpu);
        return NULL;
    }

    int id_cpu = extraer_int_buffer(handshake->buffer);
    log_info(memoria_log, "Handshake CPU recibido (Dispatch): id_cpu=%d", id_cpu);
    destruir_paquete(handshake);  // Ahora sí

    // Continuás con la atención persistente...


  bool control_key = 1;
  
  while (control_key) {
      log_info(memoria_log, "Esperando operación de CPU (fd=%d)", fd_cpu);
      int cod_op = recibir_operacion(fd_cpu);
      //op_code cod_op = recibir_operacion(cliente_fd);
      
      log_info(memoria_log, "Recibido paquete de CPU (fd=%d)", fd_cpu);

      switch (cod_op) {
        case OPCODE_OBTENER_CONFIG_PAG:
        log_info(memoria_log, "Recibida solicitud de config_pag");
        //preparamos el paquete con la config_pag
                t_buffer* buffer = crear_buffer();
                cargar_uint32_buffer(buffer, TAM_PAGINA);
                cargar_uint32_buffer(buffer, CANTIDAD_NIVELES);
                cargar_uint32_buffer(buffer, ENTRADAS_POR_TABLA);
                t_paquete* paquete = crear_paquete(OPCODE_OBTENER_CONFIG_PAG, buffer);
                enviar_paquete(paquete, fd_cpu);

                log_info(memoria_log, "paquete con el config_pag enviado a cpu");
                destruir_paquete(paquete); // agregado hasta acà
        break;

      case MENSAJE:
        //
        break;
      case OPCODE_OBTENER_MARCO:
      log_info(memoria_log_debug, "opcode obtener marco recibido");
        break;
      case OPCODE_OBTENER_INSTRUCCION:
      log_info(memoria_log_debug, "opcode obtener instrucciòn recibido");
      /*t_paquete* paq = recibir_paquete(fd_cpu); // prueba 233
      //aparece en consola[ERROR] Al intentar extraer contenido de un t_buffer vacío
      uint32_t pid = extraer_uint32_buffer(paq->buffer);
      uint32_t pc = extraer_uint32_buffer(paq->buffer);

      log_info(memoria_log_debug, "obtener instrucciòn para PID: %d (PC: %d)", pid, pc);*/
        break;
      /*case SOLICITUD_READ: {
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
      case PAQUETE:
        //
        break;
      case -1:
        log_error(memoria_log, "Desconexion de CPU");
        control_key = 0;
        break;
      default:
        log_warning(memoria_log,"Operacion desconocida de CPU");
        break;
      }
    }
    return NULL;
}