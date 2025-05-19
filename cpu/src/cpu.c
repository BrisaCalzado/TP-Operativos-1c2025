#include <cpu.h>


typedef struct {
    uint32_t pid;
    uint32_t pc;
    bool ejecutando;
    pthread_mutex_t mutex;
} contexto_ejecucion_t;

contexto_ejecucion_t contexto_actual;
t_squeue* cola_instrucciones;  // Para comunicación entre hilos
pthread_mutex_t mutex_interrupcion;
bool interrupcion_recibida;

void ciclo_de_instruccion();
char* fetch(uint32_t pid, uint32_t pc);
void enviar_interrupcion_al_kernel();

int main(int argc, char* argv[]){
    
    if (argc < 2){
    printf("Introducir identificador de la interfaz CPU. Uso: ./bin/io [identificador]\n");
    exit(EXIT_FAILURE);
    }
    
    identificador_cpu = atoi(argv[1]);

    //Archivo .log distinto para cada CPU 
    char log_file[50];
    sprintf(log_file, "loggs/cpu%d.log", identificador_cpu); 
    cpu_log = iniciar_logger(log_file, "CPU", true, LOG_LEVEL_INFO);
    log_info(cpu_log, "CPU %d iniciada", identificador_cpu);

    //cpu_log_debug = iniciar_logger("cpu-debugging.log", "CPU_LOG", 0, LOG_LEVEL_DEBUG);
    //nunca lo usamos asi q no se si vale la pena tenerlo

    cpu_config = iniciar_config("/home/utnso/tp-2025-1c-The-SysOps-Team/cpu/cpu_config.config"); 
    
    IP_MEMORIA = config_get_string_value(cpu_config, "IP_MEMORIA");
    PUERTO_MEMORIA = config_get_string_value(cpu_config, "PUERTO_MEMORIA");
    IP_KERNEL = config_get_string_value(cpu_config, "IP_KERNEL");
    PUERTO_KERNEL_DISPATCH = config_get_string_value(cpu_config, "PUERTO_KERNEL_DISPATCH");
    PUERTO_KERNEL_INTERRUPT = config_get_string_value(cpu_config, "PUERTO_KERNEL_INTERRUPT");
    ENTRADAS_TLB = config_get_int_value(cpu_config, "ENTRADAS_TLB");
    REEMPLAZO_TLB = config_get_string_value(cpu_config, "REEMPLAZO_TLB");
    ENTRADAS_CACHE = config_get_int_value(cpu_config, "ENTRADAS_CACHE");
    REEMPLAZO_CACHE = config_get_string_value(cpu_config, "REEMPLAZO_CACHE");
    RETARDO_CACHE = config_get_int_value(cpu_config, "RETARDO_CACHE");
    LOG_LEVEL = config_get_string_value(cpu_config, "LOG_LEVEL");

    //Inicializar contexto
    contexto_actual.pid = 0;
    contexto_actual.pc = 0;
    contexto_actual.ejecutando = false;
    pthread_mutex_init(&contexto_actual.mutex, NULL);
    pthread_mutex_init(&mutex_interrupcion, NULL);

    //Conectarse con memoria
    fd_memoria = crear_conexion(IP_MEMORIA, PUERTO_MEMORIA);
    log_info(cpu_log, "Conexión a Memoria exitosa");

    //Conectarse con kernel
    fd_kernel_dispatch = crear_conexion(IP_KERNEL, PUERTO_KERNEL_DISPATCH);
    log_info(cpu_log, "Conexión a Kernel Dispatch exitosa");

    fd_kernel_interrupt = crear_conexion(IP_KERNEL, PUERTO_KERNEL_INTERRUPT);
    log_info(cpu_log, "Conexión a Kernel Interrupt exitosa");

    enviar_handshake_cpu(fd_kernel_dispatch, identificador_cpu);
    log_info(cpu_log, "CPU %d: Handshake enviado al Kernel", identificador_cpu);

    // Atender los mensajes
    pthread_t hilo_kernel_dispatch, hilo_kernel_interrupt, hilo_memoria, hilo_ciclo; 
   
    pthread_create(&hilo_ciclo, NULL, (void*)ciclo_de_instruccion, NULL);

    pthread_create(&hilo_kernel_dispatch, NULL, (void*)atender_cpu_kernel_dispatch, NULL);
    pthread_create(&hilo_kernel_interrupt, NULL, (void*)atender_cpu_kernel_interrupt, NULL);
    pthread_create(&hilo_memoria, NULL, (void*)atender_cpu_memoria, NULL);

    //Esperar a que terminen
    pthread_join(hilo_kernel_dispatch, NULL);
    pthread_join(hilo_kernel_interrupt, NULL);
    pthread_join(hilo_memoria, NULL);
    pthread_join(hilo_ciclo, NULL);

    // Liberar recursos --> no se si hay que hacerlo

    return EXIT_SUCCESS;
}

void ciclo_de_instruccion() {
    while(1) {
        // Verificar si hay proceso en ejecución
        pthread_mutex_lock(&contexto_actual.mutex);
        bool ejecutando = contexto_actual.ejecutando;
        pthread_mutex_unlock(&contexto_actual.mutex);

        if(!ejecutando) {
            usleep(1000);
            continue;
        }

        // 1. FETCH
        uint32_t pid, pc;
        pthread_mutex_lock(&contexto_actual.mutex);
        pid = contexto_actual.pid;
        pc = contexto_actual.pc;
        pthread_mutex_unlock(&contexto_actual.mutex);

        char* instruccion = fetch(pid, pc);
        if(instruccion == NULL) {
            log_error(cpu_log, "PID: %d - Error al obtener instrucción en PC: %d", pid, pc);
            pthread_mutex_lock(&contexto_actual.mutex);
            contexto_actual.ejecutando = false;
            pthread_mutex_unlock(&contexto_actual.mutex);
            continue;
        }

        log_info(cpu_log, "## PID: %d - FETCH - Program Counter: %d", pid, pc);

        // 2. DECODE  -- EN EL PROX CHECKPOINT HAY QUE AGREGAR LO DE TRADUCCION (MMU Y TLB)
        char** partes = string_split(instruccion, " "); //Divide la instrucción (ej. "WRITE 8 Hola") en partes: ["WRITE", "8", "Hola", NULL]
        if(partes == NULL || partes[0] == NULL) {
            log_error(cpu_log, "PID: %d - Instrucción inválida: %s", pid, instruccion);
            free(instruccion);
            pthread_mutex_lock(&contexto_actual.mutex);
            contexto_actual.ejecutando = false;
            pthread_mutex_unlock(&contexto_actual.mutex);
            continue;
        }

        // 3. EXECUTE
        execute(partes);

        // Liberar recursos
        free(instruccion);
        string_array_free(partes);

        // 4. CHECK INTERRUPT
        pthread_mutex_lock(&mutex_interrupcion);
        if(interrupcion_recibida) {
            log_info(cpu_log, "## Llega interrupción al puerto Interrupt");
            enviar_interrupcion_al_kernel();
            interrupcion_recibida = false;
            pthread_mutex_lock(&contexto_actual.mutex);
            contexto_actual.ejecutando = false;
            pthread_mutex_unlock(&contexto_actual.mutex);
        }
        pthread_mutex_unlock(&mutex_interrupcion);
    }
}

char* fetch(uint32_t pid, uint32_t pc) {
    // Crear y enviar solicitud a memoria
    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pid);
    cargar_uint32_buffer(buffer, pc);
    
    t_paquete* paquete = crear_paquete(OPCODE_OBTENER_INSTRUCCION, buffer);
    enviar_paquete(paquete, fd_memoria);
    destruir_paquete(paquete);

    // Esperar respuesta de memoria
    t_paquete* respuesta = recibir_paquete(fd_memoria);
    if (respuesta == NULL) {
        return NULL;
    }

    if (respuesta->codigo_operacion != OPCODE_INSTRUCCION) {
        destruir_paquete(respuesta);
        return NULL;
    }

    char* instruccion = extraer_string_buffer(respuesta->buffer);
    destruir_paquete(respuesta);

    log_info(cpu_log, "### PID: %d - Obtener instrucción: %d - Instrucción: %s", pid, pc, instruccion);

    return instruccion;
}

void enviar_interrupcion_al_kernel() {
    t_buffer* buffer = crear_buffer();
    
    // Cargar los datos necesarios para la respuesta
    cargar_uint32_buffer(buffer, contexto_actual.pid);      // PID del proceso
    cargar_uint32_buffer(buffer, contexto_actual.pc);       // PC actualizado
    cargar_uint32_buffer(buffer, INTERRUPCION_SRT);         // Motivo (para SJF con desalojo)
    
    t_paquete* paquete = crear_paquete(RESPUESTA_DISPATCH, buffer);
    enviar_paquete(paquete, fd_kernel_interrupt);
    destruir_paquete(paquete);
    
    log_info(cpu_log, "## PID: %d - Desalojado por interrupción - PC: %d - Motivo: %d", contexto_actual.pid, contexto_actual.pc, INTERRUPCION_SRT);
}


void execute(char** partes_instruccion) {
    char* operacion = partes_instruccion[0];
    uint32_t pid = contexto_actual.pid;

    // NOOP
    if (strcmp(operacion, "NOOP") == 0) {
        // 1. Loggear la ejecución
        log_info(cpu_log, "## PID: %d - Ejecutando: NOOP", pid);

        // 2. Simular tiempo de ciclo (usando retardo de configuración)
        usleep(RETARDO_CACHE * 1000); // Convertir ms a microsegundos

        // 3. Incrementar el PC (contador de programa)
        pthread_mutex_lock(&contexto_actual.mutex);
        contexto_actual.pc++;
        pthread_mutex_unlock(&contexto_actual.mutex);
    }

    //Falta el restooo

    //WRITE
    //READ
    //GOTO

    //ver como hacer lo de las syscalls
}