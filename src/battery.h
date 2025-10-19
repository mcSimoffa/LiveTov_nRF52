#pragma once

#include "app_util_platform.h"
#include "nrf_section_iter.h"

#ifdef __cplusplus
extern "C" {
#endif

//----------------------------------------------------------------------------
//  DEFINITIONS
//----------------------------------------------------------------------------

// Priority levels count for the POF event handler
#define POF_HANDLER_PRIORITY_COUNT    5
#define INVALID_BATT_VOLTAGE      0xFFFF

//----------------------------------------------------------------------------
//  PUBLIC TYPES
//----------------------------------------------------------------------------
typedef void(*batt_voltage_callback_t)(uint16_t mv, bat_lvl_t pof_level);


//----------------------------------------------------------------------------
//  PUBLIC FUNCTION PROTOTYPES
//----------------------------------------------------------------------------
void battery_Startup(void);

bool battery_get_voltage(batt_voltage_callback_t cb);


#ifdef __cplusplus
}
#endif