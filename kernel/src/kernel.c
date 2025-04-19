#include <kernel.h>

#include <pthread.h> //CUANDO MODULARICE VA A IR EN OTRO LADO SEGURO

void* atender_kernel_cpu_dispatch();
void* atender_kernel_cpu_interrupt();
void* atender_kernel_io();
void* atender_kernel_memoria();


int main(int argc, char* argv[]) {

    kernel_log = iniciar_logger("kernel.log", "KERNEL_LOG", 1, LOG_LEVEL_INFO);

    kernel_log_debug = iniciar_logger("kernel-debugging.log", "KERNEL_LOG", 0, LOG_LEVEL_DEBUG);

    kernel_config = iniciar_config("/home/utnso/tp-2025-1c-The-SysOps-Team/kernel/kernel_config.config"); 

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

   // log_info(kernel_log, "El valor de IP_MEMORIA es: %s", IP_MEMORIA);

   //Iniciar server de Kernel (sockets pasivos) !!OJO capaz deberiamos hacer lo del listener en todos nuestros servers para no marearnos
  fd_cpu_dispatch_listener = iniciar_servidor(PUERTO_ESCUCHA_DISPATCH, kernel_log, "CPU: Dispatch");
  fd_cpu_interrupt_listener = iniciar_servidor(PUERTO_ESCUCHA_INTERRUPT, kernel_log, "CPU: Interrupt");
  fd_io_listener = iniciar_servidor(PUERTO_ESCUCHA_IO, kernel_log, "IO");

  
  //Conectarse con memoria
  fd_memoria = crear_conexion(IP_MEMORIA,PUERTO_MEMORIA);
  log_info(kernel_log,"Conexión a Memoria exitosa.");



  //Esperar conexiones (sockets activos)
  log_info(kernel_log, "Esperando a IO");
  fd_io = esperar_cliente(fd_io_listener, kernel_log, "IO");

  log_info(kernel_log, "Esperando a CPU: Dispatch");
  fd_cpu_dispatch = esperar_cliente(fd_cpu_dispatch_listener, kernel_log, "DISPATCH");
  
  log_info(kernel_log, "Esperando a CPU: Interrupt");
  fd_cpu_interrupt = esperar_cliente(fd_cpu_interrupt_listener, kernel_log, "INTERRUPT");




  //Atender los mensajes de CPU - Dispatch
  pthread_t hilo_cpu_dispatch;
  pthread_create(&hilo_cpu_dispatch, NULL, (void*)atender_kernel_cpu_dispatch, NULL);
  pthread_join(hilo_cpu_dispatch, NULL);
  

  //Atender los mensajes de CPU - Interrupt
  pthread_t hilo_cpu_interrupt;
  pthread_create(&hilo_cpu_interrupt, NULL, (void*)atender_kernel_cpu_interrupt, NULL);
  pthread_join(hilo_cpu_interrupt, NULL);
  

 //Atender los mensajes de IO 
  pthread_t hilo_io;
  pthread_create(&hilo_io, NULL, (void*)atender_kernel_io, NULL);
  pthread_join(hilo_io, NULL);
  
  
  
  
  //Atender los mensajes de Memoria 
  pthread_t hilo_memoria;
  pthread_create(&hilo_memoria, NULL, (void*)atender_kernel_memoria, NULL);
  pthread_join(hilo_memoria, NULL);
  
}

void* atender_kernel_cpu_dispatch() { //no se si tengo qu eponer prototipo
  bool control_key = 1;
  
  while (control_key) {
      int cod_op = recibir_operacion(fd_cpu_dispatch);  // no se si puse el fd correspondiente (puede ser el listener)
      switch (cod_op) {
      case MENSAJE:
        //
        break;
      case PAQUETE:
        //
        break;
      case -1:
        log_error(kernel_log, "Desconexion de CPU - Dispatch");
        control_key = 0;
        break;
      default:
        log_warning(kernel_log,"Operacion desconocida de CPU - Dispatch");
        break;
      }
    }
}

void* atender_kernel_cpu_interrupt() {
  bool control_key = 1;
  
  while (control_key) {
      int cod_op = recibir_operacion(fd_cpu_interrupt);  // no se si puse el fd correspondiente (puede ser el listener)
      switch (cod_op) {
      case MENSAJE:
        //
        break;
      case PAQUETE:
        //
        break;
      case -1:
        log_error(kernel_log, "Desconexion de CPU - Interrupt");
        control_key = 0;
        break;
      default:
        log_warning(kernel_log,"Operacion desconocida de CPU - Interrupt");
        break;
      }
    }
}

void* atender_kernel_io() {
  bool control_key = 1;
  
  while (control_key) {
      int cod_op = recibir_operacion(fd_io);  // no se si puse el fd correspondiente (puede ser el listener)
      switch (cod_op) {
      case MENSAJE:
        //
        break;
      case PAQUETE:
        //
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
}

void* atender_kernel_memoria() {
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
}