#include <kernel-cpu-dispatch.h>


void* atender_kernel_cpu_dispatch() { 
  bool control_key = 1;
  
  while (control_key) {
      int cod_op = recibir_operacion(fd_cpu_dispatch);  
      switch (cod_op) {
      case MENSAJE:
        //
        break;
      case PAQUETE:
        //
        break;
      case -1:
        log_error(kernel_log, "Desconexion de CPU - Dispatch");
        control_key = 0;
        break;
      default:
        log_warning(kernel_log,"Operacion desconocida de CPU - Dispatch");
        break;
      }
    }

    return NULL;
}