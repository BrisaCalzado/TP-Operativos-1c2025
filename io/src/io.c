#include <io.h>

int main(int argc, char* argv[]) {
    //saludar("io");
    //return 0;

    io_log = iniciar_logger("io.log", "IO_LOG", 1, LOG_LEVEL_INFO);
    

    io_log_debug = iniciar_logger("io-debugging.log", "IO_LOG", 0, LOG_LEVEL_DEBUG);
  
    io_config = iniciar_config("/home/utnso/tp-2025-1c-The-SysOps-Team/io/io_config.config");

    IP_KERNEL = config_get_string_value(io_config, "IP_KERNEL");
    PUERTO_KERNEL = config_get_int_value(io_config, "PUERTO_KERNEL");
    LOG_LEVEL = config_get_string_value(io_config, "LOG_LEVEL");

    //log_info(io_log, "El valor de IP_MEMORIA es: %s", IP_KERNEL);  //--> LO HICIMOS PARA COMPROBAR QUE FUNCIONE
}

