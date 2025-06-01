#include<cpu-MMU.h>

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

    t_paquete* respuesta = recibir_paquete(fd_memoria);
    config_paginacion.tam_pagina = extraer_uint32_buffer(respuesta->buffer);
    config_paginacion.niveles = extraer_uint32_buffer(respuesta->buffer);
    config_paginacion.entradas_por_tabla = extraer_uint32_buffer(respuesta->buffer);
    destruir_paquete(respuesta);

    log_info(cpu_log, "Configuración de paginación obtenida: TAM_PAGINA=%d, NIVELES=%d, ENTRADAS_POR_TABLA=%d",
             config_paginacion.tam_pagina, config_paginacion.niveles, config_paginacion.entradas_por_tabla);
}

//creo que falta agregar algo de la TLB pero es entrega siguiente :)

uint32_t traducir_direccion(uint32_t dir_logica, uint32_t pid) {
    // 1. Calcular número de página y desplazamiento
    uint32_t nro_pagina = (uint32_t)floor(dir_logica / config_paginacion.tam_pagina);
    uint32_t desplazamiento = dir_logica % config_paginacion.tam_pagina;

    // 2. Preparar solicitud para memoria
    t_buffer* buffer = crear_buffer();
    cargar_uint32_buffer(buffer, pid);
    
    // Calcular entradas para cada nivel
    for (uint32_t nivel_actual = 1; nivel_actual <= config_paginacion.niveles; nivel_actual++) {
        uint32_t exponente = (uint32_t)pow(config_paginacion.entradas_por_tabla, config_paginacion.niveles - nivel_actual);
        uint32_t divisor = (nro_pagina / exponente) % config_paginacion.entradas_por_tabla;
        cargar_uint32_buffer(buffer, divisor);
    }

    // 3. Enviar solicitud a memoria
    t_paquete* paquete = crear_paquete(OPCODE_OBTENER_MARCO, buffer);
    enviar_paquete(paquete, fd_memoria);
    destruir_paquete(paquete);

    // 4. Recibir marco físico
    t_paquete* respuesta = recibir_paquete(fd_memoria);
    uint32_t marco = extraer_uint32_buffer(respuesta->buffer);
    destruir_paquete(respuesta);

    // 5. Calcular dirección física
    uint32_t dir_fisica = (marco * config_paginacion.tam_pagina) + desplazamiento;
    
    log_debug(cpu_log, "Traducción: PID=%d, Lógica=%d → Física=%d (Página=%d, Marco=%d)",
              pid, dir_logica, dir_fisica, nro_pagina, marco);
    
    return dir_fisica;
}

/*
uint32_t traducir_direccion(uint32_t dir_logica, uint32_t pid) {
    uint32_t nro_pagina = dir_logica / config_paginacion.tam_pagina;
    uint32_t desplazamiento = dir_logica % config_paginacion.tam_pagina;
    
    // 1. Consultar TLB si está habilitada
    if(tlb.cantidad_entradas > 0) {
        uint32_t marco = tlb_obtener_marco(pid, nro_pagina);
        if(marco != -1) {
            return marco * config_paginacion.tam_pagina + desplazamiento;
        }
    }
    
    // 2. Consultar a memoria (tu implementación actual)
    uint32_t dir_fisica = traducir_direccion_memoria(pid, dir_logica);
    
    // 3. Actualizar TLB si la traducción fue exitosa
    if(tlb.cantidad_entradas > 0 && dir_fisica != -1) {
        uint32_t marco = dir_fisica / config_paginacion.tam_pagina;
        tlb_agregar_entrada(pid, nro_pagina, marco);
    }
    
    return dir_fisica;
}

*/

/*
uint32_t traducir_direccion(uint32_t dir_logica, uint32_t pid) {
    // 1. Consultar TLB
    uint32_t marco = tlb_obtener_marco(pid, dir_logica / tam_pagina);
    if(marco != -1) return marco * tam_pagina + (dir_logica % tam_pagina);
    
    // 2. Consultar memoria
    marco = consultar_memoria(pid, dir_logica);
    
    // 3. Actualizar TLB
    if(marco != -1) tlb_agregar_entrada(pid, dir_logica / tam_pagina, marco / tam_pagina);
    
    return marco;
}
*/