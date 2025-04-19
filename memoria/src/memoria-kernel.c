#include <memoria-kernel.h>


void* atender_memoria_kernel() { 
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
        log_error(memoria_log, "Desconexion de Memoria");
        control_key = 0;
        break;
      default:
        log_warning(memoria_log,"Operacion desconocida de Memoria");
        break;
      }
    }

    return NULL;
}