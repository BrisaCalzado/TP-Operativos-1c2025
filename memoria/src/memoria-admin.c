#include <memoria-admin.h>


void* atender_memoria_cliente(void* fd_ptr) {
    int fd = *(int*)fd_ptr;
    free(fd_ptr);

    log_info(memoria_log, "Esperando handshake...");
    t_paquete* handshake = recibir_paquete(fd);

    if (!handshake) {
        log_warning(memoria_log, "Cliente desconectado antes de handshake.");
        close(fd);
        return NULL;
    }

    switch (handshake->codigo_operacion) {
        case HANDSHAKE_KERNEL:
            log_info(memoria_log, "## Kernel Conectado - FD del socket:%d", fd);//obligatorio
            destruir_paquete(handshake);
            atender_memoria_kernel(fd); // Atender la sesión efímera de Kernel (cierra el fd adentro)
            break;
        case HANDSHAKE_CPU:
            log_info(memoria_log, "Cliente identificado: CPU (fd=%d)", fd);
            destruir_paquete(handshake);
            atender_memoria_cpu(fd); // Atender la sesión persistente de CPU (no cierra el fd, puede quedar abierta)
            break;
        default:
            log_warning(memoria_log, "Cliente con handshake desconocido (fd=%d)", fd);
            destruir_paquete(handshake);
            close(fd);
            break;
    }
    return NULL;
    }




/* void cargar_instrucciones(t_memoria* memoria, int pid, const char* filename) {
    FILE* file = fopen(filename, "r");
    if (!file) {
        log_error(memoria_log, "Error al abrir archivo");
        return;
    }

    // Contar líneas de instrucciones
    int lineas = 0;
    char caracter;
    while ((caracter = fgetc(file)) != EOF) {
        if (caracter == '\n') lineas++;
    }
    rewind(file);

    // Almacenar instrucciones
    t_proceso p;
    p.pid = pid;
    p.instrucciones = malloc(lineas * sizeof(char*));
    p.cantidad_instrucciones = lineas;

    char buffer[256];
    for (int i = 0; i < lineas; i++) {
        fgets(buffer, sizeof(buffer), file);
        buffer[strcspn(buffer, "\n")] = '\0';  
        p.instrucciones[i] = strdup(buffer);
    }

    // Agregar proceso a la memoria
    memoria->procesos = realloc(memoria->procesos, (memoria->cantidad_procesos + 1) * sizeof(t_proceso));
    memoria->procesos[memoria->cantidad_procesos] = p;
    memoria->cantidad_procesos++;

    fclose(file);
}

char** obtener_instrucciones(t_memoria* memoria, int pid, int* cantidad) {
    for (int i = 0; i < memoria->cantidad_procesos; i++) {
        if (memoria->procesos[i].pid == pid) {
            *cantidad = memoria->procesos[i].cantidad_instrucciones;
            return memoria->procesos[i].instrucciones;
        }
    }
    *cantidad = 0;
    return NULL;
}

int obtener_espacio_libre(t_memoria* memoria) {
    return memoria->espacio_libre;
} */