#include<cpu-paginacion.h>

t_config_paginacion config_paginacion;

//Obtengo los datos del config de memoria para la paginación
void obtener_config_paginacion_memoria() {
    t_paquete* paquete = crear_paquete(OPCODE_OBTENER_CONFIG_PAG, NULL);
    enviar_paquete(paquete,fd_memoria);
    destruir_paquete(paquete);
    //enviar_codigo(fd_memoria, OPCODE_OBTENER_CONFIG_PAG);

    log_debug(cpu_log_debug, "Esperando paquete config_pag de memoria");
    t_paquete* respuesta = recibir_paquete(fd_memoria);
    log_debug(cpu_log_debug, "Recibio respuesta del fdmemoria: %d", fd_memoria);

    if (respuesta == NULL) {
        log_error(cpu_log_debug, "No se recibió el paquete de configuración de Memoria");
        return;
    }
    log_debug(cpu_log_debug, "Paquete de configuración recibido desde Memoria");

    config_paginacion.tam_pagina = extraer_uint32_buffer(respuesta->buffer);
    config_paginacion.niveles = extraer_uint32_buffer(respuesta->buffer);
    config_paginacion.entradas_por_tabla = extraer_uint32_buffer(respuesta->buffer);
    destruir_paquete(respuesta);

    config_paginacion.cache_habilitada = (ENTRADAS_CACHE > 0);
    config_paginacion.tlb_habilitada = (ENTRADAS_TLB > 0);

    log_debug(cpu_log_debug, "Configuración de paginación obtenida: TAM_PAGINA=%d, NIVELES=%d, ENTRADAS_POR_TABLA=%d",
             config_paginacion.tam_pagina, config_paginacion.niveles, config_paginacion.entradas_por_tabla);
}

uint32_t traducir_direccion(uint32_t dir_logica, uint32_t pid) {
    if(config_paginacion.tam_pagina == 0) {
        log_error(cpu_log_debug, "Configuración de paginación no inicializada");
        return -1;
    }
    
    // 1. Calcular número de página y desplazamiento
    uint32_t nro_pagina = (uint32_t)floor(dir_logica / config_paginacion.tam_pagina);
    uint32_t desplazamiento = dir_logica % config_paginacion.tam_pagina;
    log_debug(cpu_log_debug,
    "PID: %d - Dirección lógica: %u - Página: %u - Offset: %u",
    pid, dir_logica, nro_pagina, desplazamiento);
   
    // 2. Consultar TLB 
    uint32_t marco = -1;
    if(config_paginacion.tlb_habilitada) {
        marco = tlb_obtener_marco(pid, nro_pagina);
    }
    
    // 3. Si TLB MISS o TLB deshabilitada, consultar a memoria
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
        log_debug(cpu_log_debug, "Enviando opcode_obtener_marco");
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
    log_debug(cpu_log_debug, " PID: %u, Dir física: %u",pid, dir_fisica);
    
    //LOG OBLIGATORIO
    log_info(cpu_log, "## PID: %d - OBTENER MARCO - Página: %d - Marco: %d", pid, nro_pagina, marco);
    
    return dir_fisica;
}

