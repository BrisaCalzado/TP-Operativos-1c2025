#ifndef MEMORIA_KERNEL_H_
#define MEMORIA_KERNEL_H_


#include <gestor-memoria.h>
#include <memoria-admin.h>


void* atender_memoria_kernel(int fd_kernel);
void atender_kernel_iniciar_proceso(int fd, t_paquete* paquete);

#endif
