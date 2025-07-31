#include <kernel-pcb.h>

t_pcb* crear_pcb(uint32_t pid, char* archivo_pseudocodigo, uint32_t tamanio_proceso) {
    t_pcb* pcb = malloc(sizeof(t_pcb));
    if (!pcb) return NULL;

    pthread_mutex_init(&pcb->mutex, NULL);
    pthread_mutex_lock(&pcb->mutex);

    pcb->pid = pid;
    pcb->program_counter = 0;
    pcb->estado_actual = NEW;
    pcb->archivo_pseudocodigo = strdup(archivo_pseudocodigo);
    pcb->tamanio_proceso = tamanio_proceso;
    pcb->estimacion_rafaga = ESTIMACION_INICIAL; 
    pcb->tiempo_ejecutado = 0.0;

    pcb->tiempo_inicio_dispatch = 0;
    pcb->estimacion_rafaga_al_dispatch = 0.0; 

    for(int i = 0; i < 7; i++) {
        pcb->contador_estados[i] = 0;
        pcb->tiempo_estados[i] = 0;
    }

    gettimeofday(&pcb->tiempo_inicio_estado, NULL);

    pthread_mutex_unlock(&pcb->mutex);

    log_info(kernel_log, "## (%d) Se crea el proceso - Estado: NEW", pcb->pid);

    return pcb;
}

void destruir_pcb(t_pcb* pcb) {
    if(pcb == NULL) return;

    free(pcb->archivo_pseudocodigo);
    pthread_mutex_destroy(&pcb->mutex);
    free(pcb);
}

void pcb_cambio_estado(t_pcb* pcb, t_estado nuevo_estado) {
    if(pcb == NULL) return;

    pthread_mutex_lock(&pcb->mutex);
    
    t_estado estado_anterior = pcb->estado_actual;
    struct timeval ahora;

    gettimeofday(&ahora, NULL);
    uint32_t tiempo_ms = (ahora.tv_sec - pcb->tiempo_inicio_estado.tv_sec) * 1000 +
                        (ahora.tv_usec - pcb->tiempo_inicio_estado.tv_usec) / 1000;
        
    pcb->tiempo_estados[estado_anterior] += tiempo_ms;
    pcb->contador_estados[estado_anterior]++;


    pcb->estado_actual = nuevo_estado;
    gettimeofday(&pcb->tiempo_inicio_estado, NULL);
    
    if(nuevo_estado == EXIT) {
        pcb->contador_estados[EXIT]++;
    }

    pthread_mutex_unlock(&pcb->mutex);
    
    log_info(kernel_log, "## (%d) Pasa del estado %s al estado %s",
             pcb->pid, estado_a_string(estado_anterior), estado_a_string(nuevo_estado));
}

void mostrar_metricas_pcb(t_pcb* pcb) {
    if(pcb == NULL) return;

    pthread_mutex_lock(&pcb->mutex);
    
    char buffer[1024] = {0};
    char temp[128] = {0};
    
    snprintf(buffer, sizeof(buffer), "## (%d) - Métricas de estado:", pcb->pid);
    
    const char* estados[] = {"NEW", "READY", "EXEC", "BLOCKED", "SUSP_READY", "SUSP_BLOCKED", "EXIT"};
    
    for(int i = 0; i < 7; i++) {
        snprintf(temp, sizeof(temp), " %s (%u) (%u)%s", 
                estados[i],
                pcb->contador_estados[i],
                pcb->tiempo_estados[i],
                (i < 6) ? "," : "");  
        
        strncat(buffer, temp, sizeof(buffer) - strlen(buffer) - 1);
    }
    
    pthread_mutex_unlock(&pcb->mutex);
    
    log_info(kernel_log, "%s", buffer);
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
