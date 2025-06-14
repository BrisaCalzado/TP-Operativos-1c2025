#include<cpu-MMU.h>
#include<cpu-TLB.h>

typedef struct {
    uint32_t tam_pagina;
    uint32_t niveles;
    uint32_t entradas_por_tabla;
} t_config_paginacion;

t_config_paginacion config_paginacion;

//Obtengo los datos del config de memoria para la paginación
void obtener_config_paginacion_memoria() {
    t_buffer* buffer = crear_buffer();
    t_paquete* paquete = crear_paquete(OPCODE_OBTENER_CONFIG_PAG, buffer);
    enviar_paquete(paquete, fd_memoria);
    destruir_paquete(paquete);
log_info(cpu_log, "esperando paquete config_pag de memoria");
    t_paquete* respuesta = recibir_paquete(fd_memoria);
log_info(cpu_log, "recibio respuesta del fdmemoria: %d", fd_memoria);
    if (respuesta == NULL) {
log_error(cpu_log, "No se recibió el paquete de configuración de Memoria");
    return;
}
log_info(cpu_log, "Paquete de configuración recibido desde Memoria");

    config_paginacion.tam_pagina = extraer_uint32_buffer(respuesta->buffer);
    config_paginacion.niveles = extraer_uint32_buffer(respuesta->buffer);
    config_paginacion.entradas_por_tabla = extraer_uint32_buffer(respuesta->buffer);
    destruir_paquete(respuesta);

    log_info(cpu_log, "Configuración de paginación obtenida: TAM_PAGINA=%d, NIVELES=%d, ENTRADAS_POR_TABLA=%d",
             config_paginacion.tam_pagina, config_paginacion.niveles, config_paginacion.entradas_por_tabla);
}

uint32_t traducir_direccion(uint32_t dir_logica, uint32_t pid) {
    if(config_paginacion.tam_pagina == 0) {
        log_error(cpu_log, "Configuración de paginación no inicializada");
        return -1;
    }
    
    // 1. Calcular número de página y desplazamiento
    uint32_t nro_pagina = (uint32_t)floor(dir_logica / config_paginacion.tam_pagina);
    uint32_t desplazamiento = dir_logica % config_paginacion.tam_pagina;
    
    // 2. Consultar TLB primero (si está habilitada)
    uint32_t marco = -1;
    if(tlb.cantidad_entradas > 0) {
        marco = tlb_obtener_marco(pid, nro_pagina);
    }
    
    // 3. Si TLB MISS, consultar a memoria
    if(marco == -1) {
        // Preparar solicitud para memoria
        t_buffer* buffer = crear_buffer();
        cargar_uint32_buffer(buffer, pid);
        
        // Calcular entradas para cada nivel
        for(uint32_t nivel = 1; nivel <= config_paginacion.niveles; nivel++) {
            uint32_t exponente = pow(config_paginacion.entradas_por_tabla, config_paginacion.niveles - nivel);
            uint32_t entrada = (nro_pagina / exponente) % config_paginacion.entradas_por_tabla;
            cargar_uint32_buffer(buffer, entrada);
        }

        // Enviar solicitud a memoria
        t_paquete* paquete = crear_paquete(OPCODE_OBTENER_MARCO, buffer);
        enviar_paquete(paquete, fd_memoria);
        destruir_paquete(paquete);

        // Recibir marco físico
        t_paquete* respuesta = recibir_paquete(fd_memoria);
        if(respuesta == NULL || respuesta->codigo_operacion != OPCODE_OBTENER_MARCO_RESPUESTA) {
            if(respuesta) destruir_paquete(respuesta);
            return -1;
        }
        
        marco = extraer_uint32_buffer(respuesta->buffer);
        destruir_paquete(respuesta);
        
        // Agregar a TLB
        if(tlb.cantidad_entradas > 0) {
            tlb_agregar_entrada(pid, nro_pagina, marco);
        }
    }
    
    // 4. Calcular dirección física
    uint32_t dir_fisica = (marco * config_paginacion.tam_pagina) + desplazamiento;
    
    log_info(cpu_log, "## PID: %d - OBTENER MARCO - Página: %d - Marco: %d", 
             pid, nro_pagina, marco);
    
    return dir_fisica;
}

