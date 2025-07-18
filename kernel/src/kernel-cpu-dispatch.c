#include <kernel-cpu-dispatch.h>
#include <kernel-cpu-utils.h>


void* atender_kernel_cpu_dispatch(void*fd_ptr) { 
    int fd_cpu_dispatch = *(int*)fd_ptr;
    free(fd_ptr);
    // Esperar el handshake antes de cualquier otra cosa
    t_paquete* handshake = recibir_paquete(fd_cpu_dispatch);
    if (!handshake || handshake->codigo_operacion != HANDSHAKE_CPU) {
        log_error(kernel_log, "Error de handshake con CPU (Dispatch)");
        if (handshake) destruir_paquete(handshake);
        close(fd_cpu_dispatch);
        return NULL;
    }
    int id_cpu = extraer_int_buffer(handshake->buffer);
    log_debug(kernel_log_debug, "Handshake CPU recibido (Dispatch): id_cpu=%d", id_cpu);
    destruir_paquete(handshake);

    // guardar la relación
    registrar_fd(id_cpu, fd_cpu_dispatch,true);

    return NULL;
}


void* aceptar_conexiones_dispatch(void* _) {
    while (1) {
        int fd_nuevo = esperar_cliente(fd_cpu_dispatch_listener, kernel_log, "DISPATCH");
        pthread_t hilo;
        int* fd_ptr = malloc(sizeof(int));
        *fd_ptr = fd_nuevo;
        pthread_create(&hilo, NULL, (void*)atender_kernel_cpu_dispatch, fd_ptr);
        pthread_detach(hilo);
    }
}

/*
t_pcb* buscar_pcb_por_pid(uint32_t pid) {
    // Buscar en todas las colas
    t_pcb* encontrado = buscar_en_cola(cola_new, pid);
    if (!encontrado) encontrado = buscar_en_cola(cola_ready, pid);
    if (!encontrado) encontrado = buscar_en_cola(cola_susp_ready, pid);
    return encontrado;
}

t_pcb* buscar_en_cola(t_squeue* cola, uint32_t pid) {
    t_pcb* actual = NULL;
    
    // Asumiendo que tienes una forma de iterar directamente
    for(int i = 0; i < squeue_size(cola); i++) {
        actual = squeue_get(cola, i);
        if(actual != NULL && actual->pid == pid) {
            return actual;
        }
    }
    return NULL;
}
*/


    // Procesar el resto de mensajes
    /*
    while (1) {
        t_paquete* paquete = recibir_paquete(fd_cpu_dispatch);
        if (paquete == NULL) {
            log_error(kernel_log, "Desconexión de CPU - Dispatch");
            break;
        }
        switch (paquete->codigo_operacion) {
            case OPCODE_SYSCALL: {
                uint32_t pid = extraer_uint32_buffer(paquete->buffer);
                char* tipo_syscall = extraer_string_buffer(paquete->buffer);
                t_pcb* pcb = buscar_pcb_por_pid(pid);
                if (pcb == NULL) {
                    log_error(kernel_log, "Proceso %d no encontrado para syscall %s", pid, tipo_syscall);
                    break;
                }
                log_info(kernel_log, "## (%d) - Solicitó syscall: %s", pid, tipo_syscall);
                manejar_syscall(pcb, tipo_syscall, paquete->buffer);
                free(tipo_syscall);
                break;
            }
            default:
                log_warning(kernel_log, "Operación desconocida de CPU - Dispatch: %d", paquete->codigo_operacion);
        }
        destruir_paquete(paquete);
    }
    return NULL;
}
*/

/*
t_pcb* buscar_en_cola(t_squeue* cola, uint32_t pid) {
    void _buscar_pid(t_pcb* pcb, void* result) {
        if (pcb->pid == pid) *(t_pcb**)result = pcb;
    }
    
    t_pcb* result = NULL;
    squeue_iterate(cola, _buscar_pid, &result);
    return result;
}*/

/*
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
} */