#ifndef KERNEL_IO_H_
#define KERNEL_IO_H_

#include <gestor-kernel.h>
#include <kernel-pcb.h>
#include <kernel-planificacion.h>

typedef struct {
    char* nombre;
    int id_dispositivo;
    int fd;
    //t_squeue* cola_bloqueados;
    bool ocupado;
    pthread_mutex_t mutex;
    t_pcb* proceso_actual;
} t_dispositivo_io;


typedef struct {
    t_pcb* pcb;
    int duracion_io;
    char* dispositivo_io;
    pthread_mutex_t mutex_bloqueado;
} t_bloqueado_io;

extern t_list* dispositivos_io;
extern pthread_mutex_t mutex_dispositivos_io;

void* atender_kernel_io(void* fd_io_ptr);
void* aceptar_conexiones_io(void* _);
void manejar_fin_io(t_dispositivo_io* io_que_finalizo);
t_dispositivo_io* buscar_dispositivo_io(char* nombre);


void enviar_pedido_a_io(t_dispositivo_io* io, int pid, int duracion);
void eliminar_dispositivo_io_por_fd(int fd);
void despachar_procesos_a_io(t_dispositivo_io* io);
#endif