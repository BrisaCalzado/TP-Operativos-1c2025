#include <memoria-dump.h>

char* timestamp_actual() {
    static char ts[32];
    time_t now = time(NULL);
    struct tm tm_now;
    localtime_r(&now, &tm_now); // Thread-safe
    strftime(ts, sizeof(ts), "%Y-%m-%d_%H-%M-%S", &tm_now);
    return ts;
}

bool generar_memory_dump(uint32_t pid) {
    t_proceso_memoria* proceso = buscar_proceso(pid);
    if (!proceso) {
        log_error(memoria_log_debug, "[MEMORY_DUMP] Proceso PID %u no encontrado", pid);
        return false;
    }
    usleep(RETARDO_MEMORIA*1000);

    // Armar filename: <PID>-<TIMESTAMP>.dmp
    char filename[100];
    char* ts = timestamp_actual();

    // Verificar si el path termina en '/', si no, agregarlo
    if (DUMP_PATH[strlen(DUMP_PATH) - 1] == '/')
        snprintf(filename, sizeof(filename), "%s%u-%s.dmp", DUMP_PATH, pid, ts);
    else
        snprintf(filename, sizeof(filename), "%s/%u-%s.dmp", DUMP_PATH, pid, ts);

    FILE* f = fopen(filename, "wb");
    if (!f) {
        log_error(memoria_log_debug, "[MEMORY_DUMP] No se pudo crear archivo %s", filename);
        return false;
    }

    uint32_t paginas = (proceso->tamanio + TAM_PAGINA - 1) / TAM_PAGINA;
    for (uint32_t p = 0; p < paginas; ++p) {
        t_entrada_tabla_paginas* entrada = buscar_entrada_tabla_pagina(proceso->tabla_raiz, p, CANTIDAD_NIVELES, ENTRADAS_POR_TABLA);
        void* buffer_pagina = calloc(1, TAM_PAGINA);
        int frame = entrada ? entrada->frame : -1;
        log_debug(memoria_log_debug, "[DUMP] página %u, frame %d", p,frame);
        if (entrada && entrada->presente && entrada->frame != -1) {
            // Página en RAM: copiar contenido real
            memcpy(buffer_pagina, (uint8_t*)memoria_global->espacio_usuario + entrada->frame * TAM_PAGINA, TAM_PAGINA);
            

             char ascii_muestra[8] = {0};
                for (int i = 0; i < 7; ++i) {
                    uint8_t b = ((uint8_t*)buffer_pagina)[i];
                    ascii_muestra[i] = (b >= 32 && b <= 126) ? b : '.';
                }
                log_debug(memoria_log_debug, "[DUMP] página %u: primeros bytes hex: %02X %02X %02X %02X %02X %02X %02X (%s)",
                    p,
                    ((uint8_t*)buffer_pagina)[0], ((uint8_t*)buffer_pagina)[1], ((uint8_t*)buffer_pagina)[2],
                    ((uint8_t*)buffer_pagina)[3], ((uint8_t*)buffer_pagina)[4], ((uint8_t*)buffer_pagina)[5],
                    ((uint8_t*)buffer_pagina)[6],
                    ascii_muestra
                );
        }
        // Si la página no está presente (swap), se vuelca basura/cero
        fwrite(buffer_pagina, 1, TAM_PAGINA, f);
        free(buffer_pagina);
    }

    fclose(f);
    log_debug(memoria_log_debug, "[MEMORY_DUMP] PID: %u - Archivo generado: %s", pid, filename);
    return true;
}