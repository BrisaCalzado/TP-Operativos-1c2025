#include <io.h>

int main(int argc, char* argv[]) {
    //saludar("io");
    //return 0;

    io_logger = log_create("io.log", "IO_LOG", 1, LOG_LEVEL_INFO);
    if(io_logger == NULL) {
        perror("Hubo un error con el log");
        exit(EXIT_FAILURE);
    }

    io_log_debug = log_create("io-debugging.log", "IO_LOG", 0, LOG_LEVEL_DEBUG);
    if(io_log_debug == NULL) {
        perror("Hubo un error con el log");
        exit(EXIT_FAILURE);
    }

    io_config = config_create("io_config.config"); // HABRIA QUE HACERLO CON EL PATH PARA QUE FUNCIONE POR CONSOLA

    IP_KERNEL = config_get_string_value(io_config, "IP_KERNEL");
    PUERTO_KERNEL = config_get_int_value(io_config, "PUERTO_KERNEL");
    LOG_LEVEL = config_get_string_value(io_config, "LOG_LEVEL");

    // log_info(io_logger, "El valor de IP_MEMORIA es: %s", IP_KERNEL);  //--> LO HICIMOS PARA COMPROBAR QUE FUNCIONE
}

