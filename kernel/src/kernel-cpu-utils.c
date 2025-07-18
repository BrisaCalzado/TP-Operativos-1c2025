#include <kernel-cpu-utils.h>



t_cpu_conexion* buscar_conexion_por_id(int id_cpu) {
    for (int i = 0; i < list_size(conexiones_cpu); i++) {
        t_cpu_conexion* cpu = list_get(conexiones_cpu, i);
        if (cpu->id_cpu == id_cpu) return cpu;
    }
    return NULL;
}

void registrar_fd(int id_cpu, int fd, bool es_dispatch) {
    pthread_mutex_lock(&mutex_conexiones_cpu);
    t_cpu_conexion* cpu = buscar_conexion_por_id(id_cpu);
    if (!cpu) {
        cpu = malloc(sizeof(t_cpu_conexion));
        cpu->id_cpu = id_cpu;
        cpu->fd_dispatch = -1;
        cpu->fd_interrupt = -1;
        list_add(conexiones_cpu, cpu);
    }
    if (es_dispatch) {
        cpu->fd_dispatch = fd;
    } else {
        cpu->fd_interrupt = fd;
    }

    if (cpu->fd_dispatch != -1 && cpu->fd_interrupt != -1) {
        log_debug(kernel_log_debug, "CPU %d completamente conectada: dispatch=%d, interrupt=%d", id_cpu, cpu->fd_dispatch, cpu->fd_interrupt);
        
        // Solo registrar cuando ambos FDs están disponibles
        registrar_nueva_cpu(cpu->fd_dispatch, cpu->fd_interrupt, id_cpu);
    }



    pthread_mutex_unlock(&mutex_conexiones_cpu);
}

void registrar_nueva_cpu(int fd_dispatch, int fd_interrupt, uint32_t id_cpu) {
    t_cpu* cpu = malloc(sizeof(t_cpu));
    cpu->id_cpu = id_cpu;
    cpu->fd_dispatch = fd_dispatch;
    cpu->fd_interrupt = fd_interrupt;
    cpu->proceso_actual = NULL;
    pthread_mutex_init(&cpu->mutex, NULL);
    
    pthread_mutex_lock(&mutex_cpus);
    list_add(cpus_conectadas, cpu);
    pthread_mutex_unlock(&mutex_cpus);

    // NUEVA LÍNEA: Iniciar el hilo de respuesta dedicado para esta CPU
    pthread_t hilo_respuesta;
    pthread_create(&hilo_respuesta, NULL, (void*)hilo_respuesta_por_cpu, cpu);
    pthread_detach(hilo_respuesta);

    sem_post(&sem_cpu_libre);
    
    log_info(kernel_log, "CPU %d registrada (Dispatch FD: %d, Interrupt FD: %d)", id_cpu, fd_dispatch, fd_interrupt);
}