#ifndef KERNEL_CPU_DISPATCH_H_
#define KERNEL_CPU_DISPATCH_H_

#include <gestor-kernel.h>
#include <kernel-syscalls.h>
#include <kernel-cpu-utils.h>


void* atender_kernel_cpu_dispatch(void*);
//void registrar_dispatch_fd(int , int );
void* aceptar_conexiones_dispatch(void* _);
t_pcb* buscar_pcb_por_pid(uint32_t pid);
t_pcb* buscar_en_cola(t_squeue* cola, uint32_t pid);

#endif