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
        //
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