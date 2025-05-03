#include <io.h>

int main(int argc, char* argv[]) {
    

    io_log = iniciar_logger("io.log", "IO_LOG", 1, LOG_LEVEL_INFO);
    

    io_log_debug = iniciar_logger("io-debugging.log", "IO_LOG", 0, LOG_LEVEL_DEBUG);
  
    io_config = iniciar_config("/home/utnso/tp-2025-1c-The-SysOps-Team/io/io_config.config");

    //pido nombre de interfaz al ejecutar

    if (argc < 2) {
    printf("Introducir nombre de la interfaz IO. Uso: ./bin/io [nombre]\n");
    exit(EXIT_FAILURE);
    }
    //guardo nombre
    nombre_dispositivo = argv[1];



    IP_KERNEL = config_get_string_value(io_config, "IP_KERNEL");
    PUERTO_KERNEL = config_get_string_value(io_config, "PUERTO_KERNEL");
    LOG_LEVEL = config_get_string_value(io_config, "LOG_LEVEL");

    fd_kernel = crear_conexion(IP_KERNEL, PUERTO_KERNEL);
    enviar_handshake_io(fd_kernel,nombre_dispositivo);

    log_info(io_log, "Conexión a Kernel exitosa");

   // Atender los mensaje de Kernel
    pthread_t hilo_io;
    pthread_create(&hilo_io, NULL, (void*)atender_io_kernel, NULL);
    pthread_join(hilo_io, NULL);

}


