#include <cpu-kernel-interrupt.h>

void* atender_cpu_kernel_interrupt() {
    while (1) {
        t_paquete* paquete = recibir_paquete(fd_kernel_interrupt);
        if (paquete == NULL) {
            log_error(cpu_log_debug, "Desconexión de Kernel (interrupt)");
            break;
        }

        switch (paquete->codigo_operacion) {
            case INTERRUPCION_CPU: {
                uint32_t pid = extraer_uint32_buffer(paquete->buffer);
                
                pthread_mutex_lock(&mutex_interrupcion);
                if (contexto_actual.pid == pid) { // Solo interrumpir si es el proceso actual
                    interrupcion_recibida = true; // OSEA LO DESALOJAMOS
                    log_info(cpu_log_debug, "## Interrupción recibida para PID: %d", pid);
                    // Log obligatorio -- ddeberia ir en el puerto este log
                    log_info(cpu_log, "## Llega interrupción al puerto Interrupt"); 
                }
                pthread_mutex_unlock(&mutex_interrupcion);
                break;
            }
            default:
                log_warning(cpu_log_debug, "Operación desconocida de Kernel: %d", paquete->codigo_operacion);
        }
        destruir_paquete(paquete);
    }
    return NULL;
}

/*
ACLARACIONES:
--> RECIBE UN PAQUETE DE UNA FUNCION QUE DEBERIA ESTAR EN PLANIFICADOR CORTO PLAZO SJF CON DESALOJO (KERNEL) 
DEBIDO A ESTA PARTE DE LA CONSIGNA: En caso de ser así, se debe informar al CPU que posea al Proceso con el tiempo restante más alto que debe desalojar al mismo para que pueda ser planificado el nuevo.

--> CUANDO HAGA ESA FUNCION EN KERNEL USAR EL OPCODE DE ESTA FUNCION

--> IMPORTANTE LA VARIABLE interrupcion_recibida YA QUE LA USO EN CICLO DE INSTRUCCION - CKECK INTERRUPT

*/

