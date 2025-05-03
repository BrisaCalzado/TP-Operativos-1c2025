#ifndef KERNEL_IO_H_
#define KERNEL_IO_H_

#include <gestor-kernel.h>


void* atender_kernel_io();
void manejar_fin_io(char* nombre_io);
dispositivo_io* buscar_dispositivo_io(char* nombre);

#endif