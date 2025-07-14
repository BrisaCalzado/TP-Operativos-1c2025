#ifndef CPU_CICLO_INSTRUCCION_H_
#define CPU_CICLO_INSTRUCCION_H_

#include <gestor-cpu.h>

void ciclo_de_instruccion();
char* fetch(uint32_t pid, uint32_t pc);
void string_array_free(char** array);
void enviar_interrupcion_al_kernel(t_motivo_devolucion motivo, uint32_t duracion_rafaga);
const char* motivo_a_string(t_motivo_devolucion motivo);

//EXECUTE
void execute(char** partes_instruccion, t_motivo_devolucion* motivo);
void ejecutar_NOOP(uint32_t pid);
void ejecutar_WRITE(uint32_t pid, char** partes_instruccion); 
void ejecutar_READ(uint32_t pid, char** partes_instruccion);
void ejecutar_GOTO(uint32_t pid, char** partes_instruccion);

//Syscalls

bool es_syscall(char* instruccion);
t_motivo_devolucion manejar_syscall(uint32_t pid, char** partes_instruccion);
void manejar_syscall_IO(t_buffer* buffer, uint32_t pid, char** partes_instruccion);
void manejar_syscall_INIT_PROC(t_buffer* buffer, uint32_t pid, char** partes_instruccion);
void manejar_syscall_DUMP_MEMORY(t_buffer* buffer, uint32_t pid);
void manejar_syscall_EXIT(t_buffer* buffer, uint32_t pid);

//Funciones Generales
bool validar_parametros(const char* nombre_instruccion, char** partes_instruccion, 
                       int parametros_esperados, uint32_t pid);
int contar_parametros(char** partes_instruccion);

//Monitores 
void incrementar_PC();
void actualizar_PC(uint32_t nuevo_pc);
void ejecutando_cambia_FALSE();

#endif