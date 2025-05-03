#include <kernel-pcb.h>

t_pcb* crear_pcb(uint32_t pid) {
    t_pcb* pcb = malloc(sizeof(t_pcb));

    pcb->pid = pid;
    pcb->program_counter = 0;
    pcb->estado_actual = NEW;
    
    for (int i = 0; i < 7; i++) {
        pcb->contador_estados[i] = 0;
        pcb->tiempo_estados[i] = 0;
    }
    
    pcb->tiempo_inicio_estado = clock();
    return pcb;
}

void destruir_pcb(t_pcb* pcb) {
    free(pcb);
}

// actualizamos el estado del proceso y sus metricas
void pcb_cambio_estado(t_pcb* pcb, t_estado nuevo_estado) {
    // Calcula el tiempo que estuvo en el estado anterior
    clock_t ahora = clock();
    double tiempo_transcurrido = (double)(ahora - pcb->tiempo_inicio_estado) / CLOCKS_PER_SEC * 1000; // ms
    
    // Actualiza métricas del estado anterior
    pcb->tiempo_estados[pcb->estado_actual] += (uint32_t)tiempo_transcurrido;
    pcb->contador_estados[pcb->estado_actual]++;
    
    // Cambia estado_actual al nuevo estado
    pcb->estado_actual = nuevo_estado;
    
    // Reinicia tiempo_inicio_estado con el tiempo actual.
    pcb->tiempo_inicio_estado = clock();
}