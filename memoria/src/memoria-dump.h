#pragma once

#include <gestor-memoria.h>
#include <memoria-admin.h>
#include "memoria-dump.h"
#include "memoria-finalizacion.h"
#include "memoria-suspender.h"
#include "memoria-desuspender.h"
#include <stdint.h>
#include <stdbool.h>
#include <utils/utils.h>
#include <time.h>

bool generar_memory_dump(uint32_t pid);

char* timestamp_actual();