#ifndef MEMORIA_ADMIN_H_
#define MEMORIA_ADMIN_H_


#include <gestor-memoria.h>

t_memoria* crear_memoria();
void cargar_instrucciones(t_memoria* memoria, int pid, const char* filename);
char** obtener_instrucciones(t_memoria* memoria, int pid, int* cantidad);
int obtener_espacio_libre(t_memoria* memoria);


#endif