#ifndef KERNEL_PLANIFICACION_H_
#define KERNEL_PLANIFICACION_H_

#include <gestor-kernel.h>
#include <kernel-pcb.h>
#include <kernel-memoria.h>

// Largo Plazo - FIFO
void *planificador_largo_plazo(void* arg);
void manejar_fifo();
void manejar_pmcp();
int comparar_tamanio_procesos(t_pcb* a, t_pcb* b);
void remover_de_cola_new_por_pid(uint32_t pid);
bool solicitar_inicio_a_memoria(uint32_t pid, uint32_t tamanio_proceso);
void finalizar_proceso(t_pcb* pcb);
void enviar_finalizacion_a_memoria(uint32_t pid);

//Corto Plazo - FIFO
void *planificador_corto_plazo();
t_pcb* obtener_proceso_sjf(t_squeue* cola_ready);
t_pcb* obtener_proceso_srt(t_squeue* cola_ready);
void enviar_proceso_a_cpu(t_pcb* pcb);
t_respuesta_cpu recibir_respuesta_cpu();
void procesar_respuesta_cpu(t_pcb* pcb, t_respuesta_cpu respuesta);
void evaluar_desalojo_srt(t_pcb* pcb_nuevo);
void actualizar_estimacion_rafaga(t_pcb* pcb);
void enviar_interrupcion_cpu(uint32_t pid);

#endif