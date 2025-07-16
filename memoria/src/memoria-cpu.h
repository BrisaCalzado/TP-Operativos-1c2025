#ifndef MEMORIA_CPU_H_
#define MEMORIA_CPU_H_


#include <gestor-memoria.h>
#include <memoria-admin.h>

//void* atender_memoria_cpu(int fd);
void* atender_memoria_cpu(int fd, t_paquete* handshake);//el nombre fd no importa, importa el tipo
int obtener_frame_multinivel(t_tabla_pagina* tabla_raiz, uint32_t* indices, uint32_t pid);
void contar_metricas_acceso_tabla(uint32_t pid);
void enviar_respuesta_frame(int fd_cpu, int frame);
bool leer_pagina_completa(uint32_t pid, uint32_t dir_fisica, char* buffer);


#endif