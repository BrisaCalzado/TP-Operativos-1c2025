#include <kernel-cpu-utils.h>



t_cpu_conexion* buscar_conexion_por_id(int id_cpu) {
    for (int i = 0; i < list_size(conexiones_cpu); i++) {
        t_cpu_conexion* cpu = list_get(conexiones_cpu, i);
        if (cpu->id_cpu == id_cpu) return cpu;
    }
    return NULL;
}