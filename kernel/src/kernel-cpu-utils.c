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
    log_info(kernel_log, "CPU %d completamente conectada: dispatch=%d, interrupt=%d", id_cpu, cpu->fd_dispatch, cpu->fd_interrupt);
        
    }
    pthread_mutex_unlock(&mutex_conexiones_cpu);
}