#include <memoria-frames.h>

void inicializar_tabla_frames(t_memoria_system* memoria_global){
    for (int i = 0; i < memoria_global->frames_totales; i++) {
    memoria_global->frames[i].ocupado = false;
    memoria_global->frames[i].pid = 0;
    memoria_global->frames[i].pagina = 0;
    }
    log_debug(memoria_log_debug,"si se pudo init frames");
}

int asignar_frame_libre(uint32_t pid, uint32_t pagina) {
    pthread_mutex_lock(&memoria_global->mutex);
    for (int i = 0; i < memoria_global->frames_totales; i++) {
        if (!memoria_global->frames[i].ocupado) {
            memoria_global->frames[i].ocupado = true;
            memoria_global->frames[i].pid = pid;
            memoria_global->frames[i].pagina = pagina;
            pthread_mutex_unlock(&memoria_global->mutex);
            return i; // índice del frame asignado
        }
    }
    pthread_mutex_unlock(&memoria_global->mutex);
    return -1; // no hay frames libres
}

void inicializar_frame(int frame) {
    void* inicio_frame = memoria_global->espacio_usuario + (frame * TAM_PAGINA);
    memset(inicio_frame, 0, TAM_PAGINA);
    log_debug(memoria_log_debug,"se INICIALIZO FRMAME");
}