#include <io-kernel.h>

void* atender_io_kernel() {
  bool control_key = 1;
  
  while (control_key) {
      int cod_op = recibir_operacion(fd_kernel);  
      switch (cod_op) {
      case MENSAJE:
        //
        break;
      case PAQUETE:
        t_paquete* paquete = recibir_paquete(fd_kernel);
        t_buffer* buffer = paquete->buffer;
        int duracion = extraer_int_buffer(buffer);
        destruir_buffer(buffer);

        log_info(io_log, "Recibida solicitud de IO por %d microsegundos", duracion);
        usleep(duracion);
        log_info(io_log, "IO %s completó operación de %d microsegundos", nombre_dispositivo, duracion);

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

