#include <kernel-pcb.h>

t_pcb* crear_pcb(int pid) {
    t_pcb* pcb = malloc(sizeof(*pcb));
    pcb->pid = pid;
    pcb->program_counter = 0;
    pcb->metricas_estado = list_create();
    pcb->metricas_tiempo = list_create();
    return pcb;
}

