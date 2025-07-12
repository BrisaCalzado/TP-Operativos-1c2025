#ifndef KERNEL_SYSCALLS_H_
#define KERNEL_SYSCALLS_H_

#include <gestor-kernel.h>
# include <kernel-pcb.h>
# include <kernel-planificacion.h>

void manejar_syscall(t_pcb* pcb, char* tipo_syscall, t_buffer* buffer);
/*void syscall_init_proc(char* archivo, uint32_t tamanio);
void syscall_exit(t_pcb* pcb);
void syscall_io(t_pcb* pcb, char* dispositivo, uint32_t tiempo);
void syscall_dump_memory(t_pcb* pcb);
*/
#endif