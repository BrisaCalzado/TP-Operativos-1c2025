#include <io-kernel.h>
void* atender_io_kernel() {
  while(1) {
    t_paquete* paquete = recibir_paquete(fd_kernel);
    if (paquete == NULL) {
      log_error(io_log_debug, "Desconexión de Kernel");
      break;
    }

    switch (paquete->codigo_operacion) {
    case PAQUETE:
      uint32_t pid = extraer_uint32_buffer(paquete->buffer);    
      int duracion = extraer_int_buffer(paquete->buffer);

      log_info(io_log, "## PID: %d - Inicio de IO - Tiempo: %d", pid, duracion);
      usleep(duracion * 1000); // microsegundos, mandan milisegundos
      log_info(io_log, "## PID: %d - Fin de IO", pid);

      // Avisar al Kernel que terminó la operación de IO
      t_buffer* buffer_fin = crear_buffer();
      cargar_string_buffer(buffer_fin, nombre_dispositivo);
      cargar_uint32_buffer(buffer_fin, pid);

      t_paquete* fin_io = crear_paquete(FIN_IO, buffer_fin);
      enviar_paquete(fin_io, fd_kernel);

      log_warning(io_log_debug, "envio paquete, %s", nombre_dispositivo);

      destruir_paquete(fin_io);
      break;
    
    default:
      log_warning(io_log_debug,"Operacion desconocida de Kernel");
      break;
    }
     destruir_paquete(paquete);
  }
  return NULL;
}

/*
void* atender_io_kernel() {
  bool control_key = 1;
  
  while (control_key) {
      int cod_op = recibir_operacion(fd_kernel);  
      switch (cod_op) {
      case PAQUETE:
        t_paquete* paquete = recibir_paquete(fd_kernel);
        t_buffer* buffer = paquete->buffer;
        int pid = extraer_int_buffer(buffer);      // primer int cargado
        int duracion = extraer_int_buffer(buffer); // segundo int cargado
        destruir_buffer(buffer);

        log_info(io_log, "## PID: %d - Inicio de IO - Tiempo: %d", pid, duracion);
        usleep(duracion * 1000); // microsegundos, mandan milisegundos
        log_info(io_log, "## PID: %d - Fin de IO", pid);
    

        // Avisar al Kernel que terminó la operación de IO
        t_buffer* buffer_fin = crear_buffer();
        cargar_string_buffer(buffer_fin, nombre_dispositivo);

        t_paquete* fin_io = crear_paquete(FIN_IO, buffer_fin);
        enviar_paquete(fin_io, fd_kernel);

        destruir_paquete(fin_io);
        
            break;
          case -1:
            log_error(io_log, "Desconexion de Kernel");
            control_key = 0;
            break;
          default:
            log_warning(io_log,"Operacion desconocida de Kernel");
            break;
          }
    }

    return NULL;
}
*/
