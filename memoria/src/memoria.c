#include <memoria.h>

#include <pthread.h>

void* atender_memoria_cpu();
void* atender_memoria_kernel();

int main(int argc, char* argv[]) {
    
    memoria_log = iniciar_logger("memoria.log", "MEMORIA_LOG", 1, LOG_LEVEL_INFO);
   

    memoria_log_debug = iniciar_logger("memoria-debugging.log", "MEMORIA_LOG", 0, LOG_LEVEL_DEBUG);
   

    memoria_config = iniciar_config("/home/utnso/tp-2025-1c-The-SysOps-Team/memoria/memoria_config.config"); 

    PUERTO_ESCUCHA  = config_get_string_value(memoria_config, "PUERTO_ESCUCHA");
    TAM_MEMORIA = config_get_int_value(memoria_config, "TAM_MEMORIA");
    TAM_PAGINA = config_get_int_value(memoria_config, "TAM_PAGINA");
    ENTRADAS_POR_TABLA = config_get_int_value(memoria_config, "ENTRADAS_POR_TABLA");
    CANTIDAD_NIVELES = config_get_int_value(memoria_config, "CANTIDAD_NIVELES");
    RETARDO_MEMORIA = config_get_int_value(memoria_config, "RETARDO_MEMORIA");
    PATH_SWAPFILE = config_get_string_value(memoria_config, "PATH_SWAPFILE");
    RETARDO_SWAP = config_get_int_value(memoria_config, "RETARDO_SWAP");
    LOG_LEVEL = config_get_string_value(memoria_config, "LOG_LEVEL");
    DUMP_PATH = config_get_string_value(memoria_config, "DUMP_PATH");

    log_info(memoria_log, "El valor de PUERTO_ESCUCHA es: %s", PUERTO_ESCUCHA);


    //Iniciar servidor de memoria
    fd_memoria = iniciar_servidor(PUERTO_ESCUCHA, memoria_log, "Memoria Iniciada");

   //Esperar conexion de Kernel
    log_info(memoria_log, "Esperando a Kernel");
    fd_kernel = esperar_cliente(fd_memoria, memoria_log, "MEMORIA");

    //Esperar conexion de Cpu
    log_info(memoria_log, "Esperando a la CPU");
    fd_cpu = esperar_cliente(fd_memoria, memoria_log, "CPU");

    //Atender los mensajes de CPU 
    pthread_t hilo_cpu;
    pthread_create(&hilo_cpu, NULL, (void*)atender_memoria_cpu, NULL);
    pthread_join(hilo_cpu, NULL);

    //Atender los mensajes de CPU - Interrupt
    pthread_t hilo_kernel;
    pthread_create(&hilo_kernel, NULL, (void*)atender_memoria_kernel, NULL);
    pthread_join(hilo_cpu, NULL);

 }


void* atender_memoria_cpu() { //no se si tengo qu eponer prototipo
  bool control_key = 1;
  
  while (control_key) {
      int cod_op = recibir_operacion(fd_cpu);  // no se si puse el fd correspondiente (puede ser el listener)
      switch (cod_op) {
      case MENSAJE:
        //
        break;
      case PAQUETE:
        //
        break;
      case -1:
        log_error(memoria_log, "Desconexion de CPU");
        control_key = 0;
        break;
      default:
        log_warning(memoria_log,"Operacion desconocida de CPU");
        break;
      }
    }
}

void* atender_memoria_kernel() { //no se si tengo qu eponer prototipo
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
        log_error(memoria_log, "Desconexion de Memoria");
        control_key = 0;
        break;
      default:
        log_warning(memoria_log,"Operacion desconocida de Memoria");
        break;
      }
    }
}


