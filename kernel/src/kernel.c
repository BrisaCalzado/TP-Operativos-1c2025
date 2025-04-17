#include <kernel.h>


//holaaaaa

int main(int argc, char* argv[]) {
    /*saludar("kernel");
    return 0;*/

    kernel_logger = log_create("kernel.log", "KERNEL_LOG", 1, LOG_LEVEL_INFO);
    if(kernel_logger == NULL) {
        perror("Hubo un error con el log");
        exit(EXIT_FAILURE);
    }

    kernel_log_debug = log_create("kernel-debugging.log", "KERNEL_LOG", 0, LOG_LEVEL_DEBUG);
    if(kernel_log_debug == NULL) {
        perror("Hubo un error con el log");
        exit(EXIT_FAILURE);
    }

    kernel_config = config_create("kernel_config.config"); // HABRIA QUE HACERLO CON EL PATH PARA QUE FUNCIONE POR CONSOLA

    IP_MEMORIA = config_get_string_value(kernel_config, "IP_MEMORIA");
    PUERTO_MEMORIA = config_get_string_value(kernel_config, "PUERTO_MEMORIA");
    PUERTO_ESCUCHA_DISPATCH = config_get_string_value(kernel_config, "PUERTO_ESCUCHA_DISPATCH");
    PUERTO_ESCUCHA_INTERRUPT = config_get_string_value(kernel_config, "PUERTO_ESCUCHA_INTERRUPT");
    PUERTO_ESCUCHA_IO = config_get_string_value(kernel_config, "PUERTO_ESCUCHA_IO");
    ALGORITMO_CORTO_PLAZO = config_get_string_value(kernel_config, "ALGORITMO_CORTO_PLAZO");
    ALGORITMO_INGRESO_A_READY = config_get_string_value(kernel_config, "ALGORITMO_INGRESO_A_READY");
    LOG_LEVEL = config_get_string_value(kernel_config, "LOG_LEVEL");
    ALFA = config_get_int_value(kernel_config, "ALFA");
    TIEMPO_SUSPENSION = config_get_int_value(kernel_config, "TIEMPO_SUSPENSION");

    // log_info(kernel_logger, "El valor de IP_MEMORIA es: %s", IP_MEMORIA);  --> LO HICIMOS PARA COMPROBAR QUE FUNCIONE
}
