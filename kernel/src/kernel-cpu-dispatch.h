#ifndef KERNEL_CPU_DISPATCH_H_
#define KERNEL_CPU_DISPATCH_H_

#include <gestor-kernel.h>
#include <kernel-syscalls.h>

void* atender_kernel_cpu_dispatch();
t_pcb* buscar_pcb_por_pid(uint32_t pid);
t_pcb* buscar_en_cola(t_squeue* cola, uint32_t pid);

#endif