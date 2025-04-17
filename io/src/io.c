#include <io.h>

int main(int argc, char* argv[]) {
    saludar("io");
    return 0;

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
}

