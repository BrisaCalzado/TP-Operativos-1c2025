#ifndef KERNEL_CPU_INTERRUPT_H_
#define KERNEL_CPU_INTERRUPT_H_

#include <gestor-kernel.h>
#include <kernel-cpu-utils.h>


void* atender_kernel_cpu_interrupt(void* );
void* aceptar_conexiones_interrupt(void* _);
//void registrar_interrupt_fd(int, int);
t_cpu_conexion* buscar_conexion_por_id(int);

#endif