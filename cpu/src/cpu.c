#include <cpu.h>

#include <pthread.h>

void* atender_cpu_kernel_dispatch();
void* atender_cpu_kernel_interrupt();
void* atender_cpu_memoria();

int main(int argc, char* argv[]) {
    
    cpu_log = iniciar_logger("cpu.log", "CPU_LOG", 1, LOG_LEVEL_INFO);

    cpu_log_debug = iniciar_logger("cpu-debugging.log", "CPU_LOG", 0, LOG_LEVEL_DEBUG);

    cpu_config = iniciar_config("/home/utnso/tp-2025-1c-The-SysOps-Team/cpu/cpu_config.config"); 

    IP_MEMORIA = config_get_string_value(cpu_config, "IP_MEMORIA");
    PUERTO_MEMORIA = config_get_string_value(cpu_config, "PUERTO_MEMORIA");
    IP_KERNEL = config_get_string_value(cpu_config, "IP_KERNEL");
    PUERTO_KERNEL_DISPATCH = config_get_string_value(cpu_config, "PUERTO_KERNEL_DISPATCH");
    PUERTO_KERNEL_INTERRUPT = config_get_string_value(cpu_config, "PUERTO_KERNEL_INTERRUPT");
    ENTRADAS_TLB = config_get_int_value(cpu_config, "ENTRADAS_TLB");
    REEMPLAZO_TLB = config_get_string_value(cpu_config, "REEMPLAZO_CACHE");
    ENTRADAS_CACHE = config_get_int_value(cpu_config, "ENTRADAS_CACHE");
    REEMPLAZO_CACHE = config_get_string_value(cpu_config, "REEMPLAZO_CACHE");
    RETARDO_CACHE = config_get_int_value(cpu_config, "RETARDO_CACHE");
    LOG_LEVEL = config_get_string_value(cpu_config, "LOG_LEVEL");


    //Conectarse con memoria
    fd_memoria = crear_conexion(IP_MEMORIA, PUERTO_MEMORIA);
    log_info(cpu_log, "Conexión a Memoria exitosa");


    //Conectarse con kernel
    fd_kernel_dispatch = crear_conexion(IP_KERNEL, PUERTO_KERNEL_DISPATCH);
    log_info(cpu_log, "Conexión a Kernel Dispatch exitosa");

    fd_kernel_interrupt = crear_conexion(IP_KERNEL, PUERTO_KERNEL_INTERRUPT);
    log_info(cpu_log, "Conexión a Kernel Interrupt exitosa");

    /* Mantener proceso vivo
    while (1) {
        time_t now = time(NULL);
        char* time_str = ctime(&now);
        time_str[strcspn(time_str, "\n")] = '\0';
        printf("[%s] CPU sigue vivo...\n", time_str);
        sleep(60);
    }
    LO COMENTE PORQUE VOY A INTENTAR DE HACERLO DE OTRA MANERA (CON HILOS)
    */

    // Atender los mensajes de Kernel - Dispatch
    pthread_t hilo_kernel_dispatch;
    pthread_create(&hilo_kernel_dispatch, NULL, (void*)atender_cpu_kernel_dispatch, NULL);
    pthread_join(hilo_kernel_dispatch, NULL);

    // Atender los mensajes de Kernel - Interrupt
    pthread_t hilo_kernel_interrupt;
    pthread_create(&hilo_kernel_interrupt, NULL, (void*)atender_cpu_kernel_interrupt, NULL);
    pthread_join(hilo_kernel_interrupt, NULL);

    // Atender los mensajes de Kernel - Dispatch
    pthread_t hilo_memoria;
    pthread_create(&hilo_memoria, NULL, (void*)atender_cpu_memoria, NULL);
    pthread_join(hilo_memoria, NULL);
}

void* atender_cpu_kernel_interrupt() {
  bool control_key = 1;
  
  while (control_key) {
      int cod_op = recibir_operacion(fd_kernel_interrupt);  // no se si puse el fd correspondiente (puede ser el listener)
      switch (cod_op) {
      case MENSAJE:
        //
        break;
      case PAQUETE:
        //
        break;
      case -1:
        log_error(cpu_log, "Desconexion de Kernel");
        control_key = 0;
        break;
      default:
        log_warning(cpu_log,"Operacion desconocida de Kernel");
        break;
      }
    }
}

void* atender_cpu_kernel_dispatch() {
  bool control_key = 1;
  
  while (control_key) {
      int cod_op = recibir_operacion(fd_kernel_dispatch);  // no se si puse el fd correspondiente (puede ser el listener)
      switch (cod_op) {
      case MENSAJE:
        //
        break;
      case PAQUETE:
        //
        break;
      case -1:
        log_error(cpu_log, "Desconexion de Kernel");
        control_key = 0;
        break;
      default:
        log_warning(cpu_log,"Operacion desconocida de Kernel");
        break;
      }
    }
}

void* atender_cpu_memoria() {
  bool control_key = 1;
  
  while (control_key) {
      int cod_op = recibir_operacion(fd_memoria);  // no se si puse el fd correspondiente (puede ser el listener)
      switch (cod_op) {
      case MENSAJE:
        //
        break;
      case PAQUETE:
        //
        break;
      case -1:
        log_error(cpu_log, "Desconexion de Memoria");
        control_key = 0;
        break;
      default:
        log_warning(cpu_log,"Operacion desconocida de Memoria");
        break;
      }
    }
}

