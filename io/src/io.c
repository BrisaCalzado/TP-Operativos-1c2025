#include <io.h>

#include <pthread.h>

void* atender_io_kernel();

int main(int argc, char* argv[]) {
    

    io_log = iniciar_logger("io.log", "IO_LOG", 1, LOG_LEVEL_INFO);
    

    io_log_debug = iniciar_logger("io-debugging.log", "IO_LOG", 0, LOG_LEVEL_DEBUG);
  
    io_config = iniciar_config("/home/utnso/tp-2025-1c-The-SysOps-Team/io/io_config.config");

    IP_KERNEL = config_get_string_value(io_config, "IP_KERNEL");
    PUERTO_KERNEL = config_get_string_value(io_config, "PUERTO_KERNEL");
    LOG_LEVEL = config_get_string_value(io_config, "LOG_LEVEL");

    fd_kernel = crear_conexion(IP_KERNEL, PUERTO_KERNEL);
    log_info(io_log, "Conexión a Kernel exitosa");

    /* Mantener proceso vivo
    while (1) {
        time_t now = time(NULL);
        char* time_str = ctime(&now);
        time_str[strcspn(time_str, "\n")] = '\0';
        printf("[%s] IO sigue vivo...\n", time_str);
        sleep(60);
    } 
    LO COMENTE PORQUE VOY A INTENTAR DE HACERLO DE OTRA MANERA (CON HILOS)
    */

   // Atender los mensaje de Kernel
    pthread_t hilo_io;
    pthread_create(&hilo_io, NULL, (void*)atender_io_kernel, NULL);
    pthread_join(hilo_io, NULL);

}


void* atender_io_kernel() {
  bool control_key = 1;
  
  while (control_key) {
      int cod_op = recibir_operacion(fd_kernel);  // no se si puse el fd correspondiente (puede ser el listener)
      switch (cod_op) {
      case MENSAJE:
        //
        break;
      case PAQUETE:
        //
        break;
      case -1:
        log_error(io_log, "Desconexion de Kernel");
        control_key = 0;
        break;
      default:
        log_warning(io_log,"Operacion desconocida de Kernel");
        break;
      }
    }
}