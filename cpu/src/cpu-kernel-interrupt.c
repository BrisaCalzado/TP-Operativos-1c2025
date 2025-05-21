#include <cpu-kernel-interrupt.h>

void* atender_cpu_kernel_interrupt() {
  bool control_key = 1;
  
  while (control_key) {
      int cod_op = recibir_operacion(fd_kernel_interrupt); 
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

/*
PROPUESTA DE FUNCION PARA EL PROX CHECKPOINT:
void* atender_cpu_kernel_interrupt() {
    while (1) {
        t_paquete* paquete = recibir_paquete(fd_kernel_interrupt);
        if (paquete == NULL) {
            log_error(cpu_log, "Desconexión de Kernel (interrupt)");
            break;
        }

        switch (paquete->codigo_operacion) {
            case INTERRUPCION_CPU: {
                uint32_t pid = extraer_uint32_buffer(paquete->buffer);
                
                pthread_mutex_lock(&mutex_interrupcion);
                if (contexto_actual.pid == pid) { // Solo interrumpir si es el proceso actual
                    interrupcion_recibida = true;
                    log_info(cpu_log, "## Interrupción recibida para PID: %d", pid);
                }
                pthread_mutex_unlock(&mutex_interrupcion);
                break;
            }
            default:
                log_warning(cpu_log, "Operación desconocida de Kernel: %d", paquete->codigo_operacion);
        }
        destruir_paquete(paquete);
    }
    return NULL;
}

ACLARACIONES:
--> RECIBE UN PAQUETE DE UNA FUNCION QUE DEBERIA ESTAR EN PLANIFICADOR CORTO PLAZO SJF CON DESALOJO (KERNEL) 
DEBIDO A ESTA PARTE DE LA CONSIGNA: En caso de ser así, se debe informar al CPU que posea al Proceso con el tiempo restante más alto que debe desalojar al mismo para que pueda ser planificado el nuevo.

--> CUANDO HAGA ESA FUNCION EN KERNEL USAR EL OPCODE DE ESTA FUNCION

--> IMPORTANTE LA VARIABLE interrupcion_recibida YA QUE LA USO EN CICLO DE INSTRUCCION - CKECK INTERRUPT

*/

