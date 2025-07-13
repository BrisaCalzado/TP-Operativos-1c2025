#include <kernel-memoria.h>

int conectar_a_memoria() {
    log_debug(kernel_log_debug, "Conectando a memoria en %s:%s", IP_MEMORIA, PUERTO_MEMORIA);
    
    int socket = crear_conexion(IP_MEMORIA, PUERTO_MEMORIA);
    if(socket == -1) {
        log_error(kernel_log, "Error al conectar con Memoria");
        return -1;
    }
    enviar_handshake_kernel(socket, 126); //el tamanio 126 para probar, luego lo cambiamos
    log_debug(kernel_log_debug, "Conexión efímera con Memoria establecida");
    return socket;
}

void desconectar_de_memoria(int socket) {
    close(socket);
    log_debug(kernel_log_debug, "Conexión efímera con Memoria cerrada");
}