#include <cpu-kernel-dispatch.h>

void* atender_cpu_kernel_dispatch() {
    while (1) {
        t_paquete* paquete = recibir_paquete(fd_kernel_dispatch);
        if (paquete == NULL) {
            log_error(cpu_log, "Desconexión de Kernel (dispatch)");
            break;
        }

        switch (paquete->codigo_operacion) {
            case DISPATCH_PROCESO: {
                uint32_t pid = extraer_uint32_buffer(paquete->buffer);
                uint32_t pc = extraer_uint32_buffer(paquete->buffer);
                
                pthread_mutex_lock(&contexto_actual.mutex);
                contexto_actual.pid = pid;
                contexto_actual.pc = pc;
                contexto_actual.ejecutando = true;
                pthread_mutex_unlock(&contexto_actual.mutex);
                
                log_info(cpu_log, "Proceso PID %d asignado a CPU (PC: %d)", pid, pc);
                break;
            }
            default:
                log_warning(cpu_log, "Operación desconocida de Kernel: %d", paquete->codigo_operacion);
        }
        destruir_paquete(paquete);
    }
    return NULL;
}


/*
FUNCION QUE HABIAMOS PUESTO EN UN PRINCIOPIO, NO LA BORRE TODAVIA PORQUE ME DA DUDA LA OTRA
void* atender_cpu_kernel_dispatch() {
  bool control_key = 1;
  
  while (control_key) {
      int cod_op = recibir_operacion(fd_kernel_dispatch);  
      switch (cod_op) {
      case MENSAJE:
        //
        break;
      case PAQUETE:
        //
        break;
      case -1:
        log_error(cpu_log, "Desconexion de Kernel");
        control_key = 0;
        break;
      default:
        log_warning(cpu_log,"Operacion desconocida de Kernel");
        break;
      }
    }

    return NULL;
}
*/



