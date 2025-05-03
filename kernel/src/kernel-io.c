#include <kernel-io.h>

void* atender_kernel_io() {
  bool control_key = 1;
  
  while (control_key) {
      int cod_op = recibir_operacion(fd_io);  
      switch (cod_op) {
      case MENSAJE:
        //
        break;
      case PAQUETE:
        t_paquete* paquete = recibir_paquete(fd_io);
        if (paquete->codigo_operacion == HANDSHAKE_IO) {
            char* nombre_io = extraer_string_buffer(paquete->buffer);

            dispositivo_io* nuevo = malloc(sizeof(dispositivo_io));
            nuevo->nombre = nombre_io;
            nuevo->fd = fd_io;
            nuevo->cola_bloqueados = queue_create();
            nuevo->ocupado = false;

            list_add(dispositivos_io, nuevo);
            log_info(kernel_log, "Se conectó IO: %s", nombre_io);
          } else if (paquete->codigo_operacion == FIN_IO) {
            char* nombre_io = extraer_string_buffer(paquete->buffer);
            manejar_fin_io(nombre_io); // función que crearemos ahora
          }
        destruir_paquete(paquete);
        break;
      case -1:
        log_error(kernel_log, "Desconexion de IO");
        control_key = 0;
        break;
      default:
        log_warning(kernel_log,"Operacion desconocida de IO");
        break;
      }
    }
    return NULL;
}

void manejar_fin_io(char* nombre_io) {
    dispositivo_io* io = buscar_dispositivo_io(nombre_io);
    if (!io) return;

    io->ocupado = false;
    log_info(kernel_log, "IO %s finalizó operación", nombre_io);

/*     if (!queue_is_empty(io->cola_bloqueados)) {
        // Desencolar próximo proceso bloqueado y enviarlo a la IO
        pcb* siguiente = queue_pop(io->cola_bloqueados);
        enviar_proceso_a_io(io, siguiente);
    } */
}


dispositivo_io* buscar_dispositivo_io(char* nombre) {
    for (int i = 0; i < list_size(dispositivos_io); i++) {
        dispositivo_io* io = list_get(dispositivos_io, i);
        if (strcmp(io->nombre, nombre) == 0) {
            return io;
        }
    }
    return NULL;
}


/* void enviar_proceso_a_io(dispositivo_io* io, pcb* proceso) {
    t_buffer* buffer = crear_buffer();
    cargar_int_buffer(buffer, proceso->pid);
    cargar_int_buffer(buffer, proceso->tiempo_bloqueo); // o duración de IO

    t_paquete* paquete = crear_paquete(PAQUETE, buffer);
    enviar_paquete(paquete, io->fd);
    destruir_paquete(paquete);

    io->ocupado = true;
    log_info(kernel_log, "Proceso %d enviado a IO %s", proceso->pid, io->nombre);
} */