#include <kernel-cpu-interrupt.h>
#include <kernel-cpu-utils.h>

void* atender_kernel_cpu_interrupt(void* fd_ptr) {
    int fd_cpu_interrupt = *(int*)fd_ptr;
    free(fd_ptr);

    // Esperar handshake
    t_paquete* handshake = recibir_paquete(fd_cpu_interrupt);
    if (!handshake || handshake->codigo_operacion != HANDSHAKE_CPU) {
        log_error(kernel_log, "Error de handshake con CPU (Interrupt)");
        if (handshake) destruir_paquete(handshake);
        close(fd_cpu_interrupt);
        return NULL;
    }
    int id_cpu = extraer_int_buffer(handshake->buffer);
    log_debug(kernel_log_debug, "Handshake CPU recibido (Interrupt): id_cpu =%d", id_cpu);
    destruir_paquete(handshake);

    // Registrar la relación
    registrar_fd(id_cpu, fd_cpu_interrupt,false);

    // Procesar mensajes
    /*bool control_key = true;
    while (control_key) {
        int cod_op = recibir_operacion(fd_cpu_interrupt); 
        switch (cod_op) {
            case MENSAJE:
                // Manejar MENSAJE
                break;
            case PAQUETE:
                // Manejar PAQUETE
                break;
            case -1:
                log_error(kernel_log, "Desconexion de CPU - Interrupt");
                control_key = false;
                break;
            default:
                log_warning(kernel_log,"Operacion desconocida de CPU - Interrupt");
                break;
        }
    }

    close(fd_cpu_interrupt);*/
    return NULL;
}

void* aceptar_conexiones_interrupt(void* _) {
    while (1) {
        int fd_nuevo = esperar_cliente(fd_cpu_interrupt_listener, kernel_log, "INTERRUPT");
        pthread_t hilo;
        int* fd_ptr = malloc(sizeof(int));
        *fd_ptr = fd_nuevo;
        pthread_create(&hilo, NULL, (void*)atender_kernel_cpu_interrupt, fd_ptr);
        pthread_detach(hilo);
    }
}

