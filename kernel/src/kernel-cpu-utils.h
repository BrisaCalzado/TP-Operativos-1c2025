#ifndef KERNEL_CPU_UTILS_H_
#define KERNEL_CPU_UTILS_H_
#include <gestor-kernel.h>
#include <kernel-pcb.h>

typedef struct {
    int id_cpu;
    int fd_dispatch;
    int fd_interrupt;
} t_cpu_conexion;

t_cpu_conexion* buscar_conexion_por_id(int id_cpu);
void registrar_fd(int id_cpu, int fd, bool es_dispatch);


void registrar_nueva_cpu(int fd_dispatch, int fd_interrupt, uint32_t id_cpu);

void* hilo_respuesta_por_cpu(void* args);

#endif