#include <kernel-memoria.h>

int conectar_a_memoria() {
    log_info(kernel_log, "Conectando a memoria en %s:%s", IP_MEMORIA, PUERTO_MEMORIA);
    
    int socket = crear_conexion(IP_MEMORIA, PUERTO_MEMORIA);
    if(socket == -1) {
        log_error(kernel_log, "Error al conectar con Memoria");
        return -1;
    }
    enviar_handshake_kernel(socket, 126); //el tamanio 126 para probar, luego lo cambiamos
    log_info(kernel_log, "Conexión efímera con Memoria establecida");
    return socket;
}

void desconectar_de_memoria(int socket) {
    close(socket);
    log_info(kernel_log, "Conexión efímera con Memoria cerrada");
}

/*void* atender_kernel_memoria() {
  bool control_key = 1;
  
  while (control_key) {
      int cod_op = recibir_operacion(fd_memoria);  
      switch (cod_op) {
      case MENSAJE:
        //
        break;
      case PAQUETE:
        //
        break;
      case -1:
        log_error(kernel_log, "Desconexion de Memoria");
        control_key = 0;
        break;
      default:
        log_warning(kernel_log,"Operacion desconocida de Memoria");
        break;
      }
    }
    return NULL;
}*/