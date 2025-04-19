#include <memoria-cpu.h>

void* atender_memoria_cpu() { //no se si tengo qu eponer prototipo
  bool control_key = 1;
  
  while (control_key) {
      int cod_op = recibir_operacion(fd_cpu);  // no se si puse el fd correspondiente (puede ser el listener)
      switch (cod_op) {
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