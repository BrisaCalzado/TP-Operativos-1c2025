#include <cpu-kernel-interrupt.h>

void* atender_cpu_kernel_interrupt() {
    while (1) {
        t_paquete* paquete = recibir_paquete(fd_kernel_interrupt);
        if (paquete == NULL) {
            log_debug(cpu_log_debug, "Desconexión de Kernel (interrupt)");
            break;
        }

        switch (paquete->codigo_operacion) {
            case INTERRUPCION_CPU: {
                uint32_t pid = extraer_uint32_buffer(paquete->buffer);
                
                pthread_mutex_lock(&mutex_interrupcion);
                if (contexto_actual.pid == pid) {
                        interrupcion_recibida = true; 
                        log_debug(cpu_log_debug, "## Interrupción recibida para PID: %d", pid);
                        // Log obligatorio 
                        log_info(cpu_log, "## Llega interrupción al puerto Interrupt"); 
                }
                pthread_mutex_unlock(&mutex_interrupcion);
                break;
            }
            default:
                log_debug(cpu_log_debug, "Operación desconocida de Kernel: %d", paquete->codigo_operacion);
        }
        destruir_paquete(paquete);
    }
    return NULL;
}