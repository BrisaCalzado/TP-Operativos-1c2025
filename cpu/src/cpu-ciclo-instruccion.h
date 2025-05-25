#ifndef CPU_CICLO_INSTRUCCION_H_
#define CPU_CICLO_INSTRUCCION_H_

#include <gestor-cpu.h>

void ciclo_de_instruccion();
char* fetch(uint32_t pid, uint32_t pc);
void string_array_free(char** array);
void enviar_interrupcion_al_kernel();

//EXECUTE
void execute(char** partes_instruccion);
void ejecutar_NOOP(uint32_t pid);
void ejecutar_WRITE(uint32_t pid, char** partes_instruccion); 
void ejecutar_READ(uint32_t pid, char** partes_instruccion);
void ejecutar_GOTO(uint32_t pid, char** partes_instruccion);

//Syscalls

//Monitores 
void incrementar_PC();
void actualizar_PC(uint32_t nuevo_pc);
void ejecutando_cambia_FALSE();

#endif