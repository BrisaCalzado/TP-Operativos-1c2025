#ifndef KERNEL_PLANIFICACION_H_
#define KERNEL_PLANIFICACION_H_

#include <gestor-kernel.h>
#include <kernel-pcb.h>
#include <kernel-memoria.h>

// Largo Plazo 
void *planificador_largo_plazo(void* arg);
void manejar_fifo();
void manejar_pmcp();
bool ordenar_por_tamanio(void* a, void* b);
void remover_de_cola_por_pid(t_squeue* cola, uint32_t pid);
bool solicitar_inicio_a_memoria(uint32_t pid, uint32_t tamanio_proceso, char* archivo_pseudocodigo);
void finalizar_proceso(t_pcb* pcb);
void enviar_finalizacion_a_memoria(uint32_t pid);

//Corto Plazo 
void *planificador_corto_plazo();
t_pcb* obtener_proceso_sjf(t_squeue* cola_ready);
t_pcb* obtener_proceso_srt(t_squeue* cola_ready);
t_cpu* obtener_cpu_libre();
void enviar_proceso_a_cpu(t_pcb* pcb, t_cpu* cpu);
void* manejar_respuesta_cpu(void* args);
void procesar_respuesta_cpu(t_pcb* pcb, t_respuesta_cpu respuesta, t_cpu* cpu);
void evaluar_desalojo_srt(t_pcb* pcb_nuevo);
void actualizar_estimacion_rafaga(t_pcb* pcb);
void enviar_interrupcion_cpu(uint32_t pid, uint32_t id_cpu);
t_cpu* buscar_cpu_por_id(uint32_t id_cpu);

void* hilo_respuesta_por_cpu(void* args);
t_pcb* buscar_pcb_por_pid(uint32_t pid);
t_pcb* buscar_en_cola(t_squeue* cola, uint32_t pid);
bool cpu_esta_conectada(t_cpu* cpu);
void limpiar_cpus_desconectadas();


void syscall_init_proc(char* archivo, uint32_t tamanio);
void syscall_exit(t_pcb* pcb);
void syscall_io(t_pcb* pcb, char* dispositivo, uint32_t tiempo);
void syscall_dump_memory(t_pcb* pcb);

//Mediano Plazo
void* planificador_mediano_plazo (void* args);
void suspender_proceso(t_pcb* pcb);
bool enviar_a_swap(uint32_t pid);
bool desuspender_proceso(uint32_t pid);

// ojo revisar
//void registrar_nueva_cpu(int fd_dispatch, int fd_interrupt, uint32_t id_cpu);
uint64_t get_current_time_milliseconds();


#endif