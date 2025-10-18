#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void vibro_Init(void);

void vibro_Run(uint32_t duration_ms);

void vibro_Stop(void);

#ifdef __cplusplus
}
#endif