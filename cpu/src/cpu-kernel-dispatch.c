#include <cpu-kernel-dispatch.h>

void* atender_cpu_kernel_dispatch() {
    while (1) {
        t_paquete* paquete = recibir_paquete(fd_kernel_dispatch);
        if (paquete == NULL) {
            log_debug(cpu_log_debug, "Desconexión de Kernel (dispatch)");
            break;
        }

        switch (paquete->codigo_operacion) {
            case DISPATCH_PROCESO: {
                uint32_t pid = extraer_uint32_buffer(paquete->buffer);
                uint32_t pc = extraer_uint32_buffer(paquete->buffer);
                
                pthread_mutex_lock(&contexto_actual.mutex);
                contexto_actual.pid = pid;
                contexto_actual.pc = pc;
                //contexto_actual.ejecutando = true;
                pthread_mutex_unlock(&contexto_actual.mutex);
                
                log_debug(cpu_log_debug, "Proceso PID %d asignado a CPU %d (PC: %d)", pid, identificador_cpu, pc);
                
                // Señalizar al hilo del ciclo de instrucción que hay un nuevo proceso
                sem_post(&sem_ciclo_instruccion);
                log_warning(cpu_log_debug, "paso semaforo");
                
                break;
            }
            default:
                log_debug(cpu_log_debug, "Operación desconocida de Kernel: %d", paquete->codigo_operacion);
        }
        destruir_paquete(paquete);
    }
    return NULL;
}





