
#ifndef KERNEL_MEMORIA_H_
#define KERNEL_MEMORIA_H_

#include <gestor-kernel.h>


void* atender_kernel_memoria();
int conectar_a_memoria();
void desconectar_de_memoria(int socket);

#endif