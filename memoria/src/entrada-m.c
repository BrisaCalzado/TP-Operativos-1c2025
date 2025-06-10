
//#include "entrada-m.h"
#include "config.h"
#include "gestor-memoria.h"
typedef struct {
    int ocupado;      // 0 = libre, 1 = ocupado
    int pid;          // PID del proceso que usa este marco
    int pagina;       // Número de página del proceso
} t_frame;

typedef struct {
    int presente;
    int marco; // solo válido si estamos en el último nivel
    void* siguiente_nivel; // puntero genérico al siguiente nivel
} t_entrada_tabla;

typedef struct {
    t_entrada_tabla* entradas; // arreglo dinámico
} t_tabla_paginas;

/*typedef struct {
    t_frame* frames;
    int cantidad_frames;
} t_memoria;   */
typedef struct {
    int cantidad_frames;
    t_frame* frames;
    t_config_memoria* config;
} t_memoria_principal;

//inicializamosla memoria


t_memoria_principal* crear_memoria_principal(t_config_memoria* config) {
    t_memoria_principal* mp = malloc(sizeof(t_memoria_principal));
    // Verificación de malloc
    if (mp == NULL) {
        perror("Error al asignar memoria para la memoria principal");
        exit(1);  // O manejar el error de otra forma
    }
    mp->cantidad_frames = config->tam_memoria / config->tam_pagina;
    mp->frames = malloc(mp->cantidad_frames * sizeof(t_frame));
    // Verificación de malloc para frames
    if (mp->frames == NULL) {
        perror("Error al asignar frames de memoria");
        free(mp);  // Liberamos la memoria previamente asignada
        exit(1);   // O manejar el error de otra forma
    }
    //luego inicializamos frames
    for (int i = 0; i < mp->cantidad_frames; i++) {
        mp->frames[i].ocupado = 0;
        mp->frames[i].pid = -1;
        mp->frames[i].pagina = -1;
    }

    mp->config = config;
    return mp;
}

//para cada proceso creo una tabla multinivel

t_tabla_paginas* crear_tabla_nivel(int nivel_actual, int nivel_maximo, int entradas_por_tabla) {
    t_tabla_paginas* tabla = malloc(sizeof(t_tabla_paginas));

    // Verificación de malloc para tabla
    if (tabla == NULL) {
        perror("Error al asignar memoria para la tabla de páginas");
        exit(1);
    }

    tabla->entradas = malloc(sizeof(t_entrada_tabla) * entradas_por_tabla);

    // Verificación de malloc para entradas de tabla
    if (tabla->entradas == NULL) {
        perror("Error al asignar entradas de tabla de páginas");
        free(tabla);
        exit(1);
    }

    // Inicializar las entradas de la tabla
    for (int i = 0; i < entradas_por_tabla; i++) {
        tabla->entradas[i].presente = 0;
        tabla->entradas[i].marco = -1;

        if (nivel_actual < nivel_maximo - 1) {
            tabla->entradas[i].siguiente_nivel = crear_tabla_nivel(nivel_actual + 1, nivel_maximo, entradas_por_tabla);
        } else {
            tabla->entradas[i].siguiente_nivel = NULL;
        }
    }

    return tabla;
}


// Encuentra y asigna un marco libre. Retorna el índice del frame o -1 si no hay ninguno disponible.
int asignar_marco(t_memoria_principal* memoria, int pid, int pagina) {
    if (!memoria) {
        perror("asignar_marco: Error - Puntero a memoria principal nulo");
        return -1; // Error: Puntero nulo
    }
    if (!memoria->frames) {
        perror("asignar_marco: Error - Frames de memoria no inicializados");
        return -1; // Error: Frames no inicializados
    }
    
    for (int i = 0; i < memoria->cantidad_frames; i++) {
        if (memoria->frames[i].ocupado == 0) {
            memoria->frames[i].ocupado = 1;
            memoria->frames[i].pid = pid;
            memoria->frames[i].pagina = pagina;
            return i;
        }
    }
    perror("asignar_marco: Error - No hay frames disponibles");
    return -1; // No hay frames disponibles
}
// Libera un marco, estableciéndolo como no ocupado.
void liberar_marco(t_memoria_principal* memoria, int frame_index) {
    if (!memoria) {
        perror("liberar_marco: Error - Puntero a memoria principal nulo");
        return; // Error: Puntero nulo
    }
    if (!memoria->frames) {
        perror("liberar_marco: Error - Frames de memoria no inicializados");
        return; // Error: Frames no inicializados
    }
    if (frame_index >= 0 && frame_index < memoria->cantidad_frames) {
        memoria->frames[frame_index].ocupado = 0;
        memoria->frames[frame_index].pid = -1;
        memoria->frames[frame_index].pagina = -1;
    } else {
        perror("liberar_marco: Error - Índice de frame inválido");
    }
}

//
void liberar_tabla_nivel(t_tabla_paginas* tabla, int nivel_actual, int nivel_maximo, int entradas_por_tabla) {
    if (!tabla) return;

    // Primero liberamos recursivamente el siguiente nivel si existe
    for (int i = 0; i < entradas_por_tabla; i++) {
        if (nivel_actual < nivel_maximo - 1 && tabla->entradas[i].siguiente_nivel != NULL) {
            // Llamada recursiva para liberar el siguiente nivel
            liberar_tabla_nivel((t_tabla_paginas*) tabla->entradas[i].siguiente_nivel, nivel_actual + 1, nivel_maximo, entradas_por_tabla);
        }
    }
    // Después liberamos las entradas de la tabla en este nivel
    free(tabla->entradas);
    tabla->entradas = NULL;  // Claro, faltaba poner en NULL el puntero
    free(tabla);              // Liberamos la tabla de páginas misma
}


void liberar_memoria_principal(t_memoria_principal* memoria) {
    if (!memoria) return;

    free(memoria->frames);
    free(memoria);
}

// Ejemplo de uso (para probar las funciones):
/*
int main() {
    // Necesitas una estructura t_config_memoria válida para crear la memoria principal.
    t_config_memoria config;
    config.tam_memoria = 4096; // Ejemplo: 4KB de memoria
    config.tam_pagina = 256;   // Ejemplo: Páginas de 256 bytes
    t_memoria_principal* memoria = crear_memoria_principal(&config);
    if (memoria == NULL) {
        perror("Error al crear la memoria principal");
        return 1;
    }
    // Asignar un marco
    int frame_index = asignar_marco(memoria, 123, 0); // PID 123, página 0
    if (frame_index != -1) {
        printf("Marco asignado en el índice: %d\n", frame_index);
        printf("PID del marco: %d\n", memoria->frames[frame_index].pid);
        printf("Página del marco: %d\n", memoria->frames[frame_index].pagina);
    } else {
        printf("No hay marcos disponibles.\n");
    }
    // Liberar el marco
    liberar_marco(memoria, frame_index);
    printf("Marco liberado en el índice: %d\n", frame_index);
    // Verificar que el marco se haya liberado
    if (frame_index != -1) {
        printf("Estado del marco (después de liberar): ocupado=%d, pid=%d, pagina=%d\n",
               memoria->frames[frame_index].ocupado, memoria->frames[frame_index].pid, memoria->frames[frame_index].pagina);
    }
    liberar_memoria_principal(memoria); // Liberar la memoria principal al final
    return 0;
}
*/