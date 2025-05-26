#include <kernel-cpu-interrupt.h>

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
    log_info(kernel_log, "Handshake CPU recibido (Interrupt): id_cpu=%d", id_cpu);
    destruir_paquete(handshake);

    // Registrar la relación id_cpu <-> fd_cpu_interrupt en tu estructura compartida
    //registrar_interrupt_fd(id_cpu, fd_cpu_interrupt);

    // Procesar mensajes
    bool control_key = true;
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

    close(fd_cpu_interrupt);
    return NULL;
}

/* void registrar_interrupt_fd(int id_cpu, int fd_interrupt) {
    pthread_mutex_lock(&mutex_conexiones_cpu);
    t_cpu_conexion* cpu = buscar_conexion_por_id(id_cpu); 
    if (cpu) {
        cpu->fd_interrupt = fd_interrupt;
    } else {
        cpu = malloc(sizeof(t_cpu_conexion));
        cpu->id_cpu = id_cpu;
        cpu->fd_dispatch = -1;
        cpu->fd_interrupt = fd_interrupt;
        list_add(conexiones_cpu, cpu);
    }
    pthread_mutex_unlock(&mutex_conexiones_cpu);
}
//esta funcion es para las dos cpu asi q deberia ser una para ambas!!!!!!
t_cpu_conexion* buscar_conexion_por_id(int id_cpu) {
    for (int i = 0; i < list_size(conexiones_cpu); i++) {
        t_cpu_conexion* cpu = list_get(conexiones_cpu, i);
        if (cpu->id_cpu == id_cpu) return cpu;
    }
    return NULL;
} */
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

