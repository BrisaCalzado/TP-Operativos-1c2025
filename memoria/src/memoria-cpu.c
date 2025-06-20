#include <memoria-cpu.h>

/*void* atender_memoria_cpu(void*fd_ptr) { 
    int fd_cpu_dispatch = *(int*)fd_ptr;
    free(fd_ptr);*/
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