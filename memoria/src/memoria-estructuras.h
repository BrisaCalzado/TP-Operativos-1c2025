//////////////////////////////////PAGINAS
// Estructura para tablas de páginas multinivel

typedef struct t_tabla_pagina t_tabla_pagina; // Forward declaration (Anunciar al compilador que existe un struct con un nombre específico, pero sin dar su definición completa en ese momento. 
//esto lo hago pq se referencian mutuamente

typedef struct {
    int frame; // Solo válido en el último nivel. -1 si no está en memoria
    bool presente;
    bool modificada;
    int swap_offset; // -1 si no está en SWAP
    t_tabla_pagina* subtabla; // NULL si es una entrada del último nivel
} t_entrada_tabla_pagina;


typedef struct {
    uint32_t* entradas; // Índices para cada nivel
    uint32_t offset; // Desplazamiento dentro de la página
} t_direccion_logica;


/// 
typedef struct {
    uint32_t pid;
    uint32_t tamanio; // en bytes
    char** instrucciones; // array de strings
    int cantidad_instrucciones;
    t_tabla_pagina* tabla_raiz;

    // Para SWAP
    int swap_slot;
    bool en_swap;
    // Métricas
    int accesos_tabla_paginas;
    int instrucciones_solicitadas;
    int bajadas_swap;
    int subidas_mem_prin;
    int lecturas_mem;
    int escrituras_mem;

    // Otros campos: offset en swap, estado, etc.
} t_proceso_memoria;

typedef struct {
    void* espacio_usuario; // Espacio contiguo de memoria
    t_list* procesos; // Procesos activos
    int frames_libres; // Marcos libres
    int frames_totales; // Marcos totales
    pthread_mutex_t mutex; // Para concurrencia
} t_memoria_system;
