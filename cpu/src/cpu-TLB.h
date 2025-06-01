#ifndef CPU_TLB_H_
#define CPU_TLB_H_

#include <gestor-cpu.h>

typedef struct {
    uint32_t pid;      // ID del proceso dueño de la entrada
    uint32_t pagina;   // Número de página lógica
    uint32_t marco;    // Número de marco físico
    // Campos para algoritmos de reemplazo:
    uint64_t tiempo_creacion; //solo para FIFO
    uint64_t ultimo_acceso; // sola para LRU 
    bool referencia;    // Para algoritmos CLOCK (aunque no se piden en TLB)
} t_entrada_tlb;

typedef struct {
    t_list* entradas;       // Lista de entradas TLB
    uint32_t cantidad_entradas;     // Máximo de entradas (de config)
    char* algoritmo_reemplazo;          // "FIFO" o "LRU" (de config)
    pthread_mutex_t mutex;
    uint64_t contador_tiempo;           
} t_tlb;

// OJO CON LAS COSAS DE CONFIG

extern t_tlb tlb;  // Variable global

void tlb_init(uint32_t entradas, const char* algoritmo);
uint32_t tlb_obtener_marco(uint32_t pid, uint32_t pagina);
void tlb_agregar_entrada(uint32_t pid, uint32_t pagina, uint32_t marco);
void tlb_destroy();
void tlb_limpiar_por_proceso(uint32_t pid);

#endif
