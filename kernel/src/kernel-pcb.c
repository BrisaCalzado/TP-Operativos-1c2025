#include <kernel-pcb.h>

t_pcb* crear_pcb(uint32_t pid, char* archivo_pseudocodigo, uint32_t tamanio_proceso) {
    t_pcb* pcb = malloc(sizeof(t_pcb));

    pthread_mutex_lock(&pcb->mutex);
    pcb->pid = pid;
    pcb->program_counter = 0;
    pcb->estado_actual = NEW;
    pcb->archivo_pseudocodigo = strdup(archivo_pseudocodigo);
    pcb->tamanio_proceso = tamanio_proceso;
    pthread_mutex_unlock(&pcb->mutex);

    // Inicializar métricas
    for(int i = 0; i < 7; i++) {
        pcb->contador_estados[i] = 0;
        pcb->tiempo_estados[i] = 0;
    }

    pcb->tiempo_inicio_estado = clock();

    // Inicializar campos nuevos para SJF/SRT
    pcb->estimacion_rafaga = ESTIMACION_INICIAL; // Inicialmente es la del archivo de pseudocodigo
    pcb->tiempo_ejecutado = 0;
    pthread_mutex_init(&pcb->mutex, NULL);

    log_info(kernel_log, "## (%d) Se crea el proceso - Estado: NEW", pcb->pid); // Log obligatorio de creación de proceso

    return pcb;
}

void destruir_pcb(t_pcb* pcb) {
    if(pcb == NULL) return;

    free(pcb->archivo_pseudocodigo);
    pthread_mutex_destroy(&pcb->mutex);
    free(pcb);
}

// actualizamos el estado del proceso y sus metricas
void pcb_cambio_estado(t_pcb* pcb, t_estado nuevo_estado) {
    if(pcb == NULL) return;

    pthread_mutex_lock(&pcb->mutex);
    
    t_estado estado_anterior = pcb->estado_actual;  // Guardar estado anterior

    // Calcula el tiempo que estuvo en el estado anterior
    clock_t ahora = clock();
    double tiempo_transcurrido = (double)(ahora - pcb->tiempo_inicio_estado) / CLOCKS_PER_SEC * 1000; // ms
    
    // Actualiza métricas del estado anterior
    pcb->tiempo_estados[pcb->estado_actual] += (uint32_t)tiempo_transcurrido;
    pcb->contador_estados[pcb->estado_actual]++;
    
    // Cambia estado_actual al nuevo estado
    pcb->estado_actual = nuevo_estado;
    
    
    if (nuevo_estado == EXIT) {
        pcb->contador_estados[EXIT]++;
    } else {
        pcb->tiempo_inicio_estado = clock();
        pcb->contador_estados[nuevo_estado]++;
    }

    pthread_mutex_unlock(&pcb->mutex);

    // Log obligatorio según consigna
    log_info(kernel_log, "## (%d) Pasa del estado %s al estado %s", pcb->pid, estado_a_string (estado_anterior), estado_a_string (nuevo_estado));
}

const char* estado_a_string(t_estado estado) {
    switch (estado) {
        case NEW:               return "NEW";
        case READY:             return "READY";
        case EXEC:              return "EXEC";
        case BLOCKED:           return "BLOCKED";
        case SUSP_READY:        return "SUSP_READY";
        case SUSP_BLOCKED:      return "SUSP_BLOCKED";
        case EXIT:              return "EXIT";
        default:                return "DESCONOCIDO";
    }
}
