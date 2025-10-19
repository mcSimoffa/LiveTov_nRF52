#pragma once

#include <stdint.h>
#include <stdbool.h>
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

//----------------------------------------------------------------------------
//  PUBLIC TYPES
//----------------------------------------------------------------------------
/*!
  \brief the battery levels mnemonics
 */
typedef enum
{
  BAT_LVL_2V8,
  BAT_LVL_2V7,
  BAT_LVL_2V6,
  BAT_LVL_2V5,
  BAT_LVL_2V4,
  BAT_LVL_2V3,
  BAT_LVL_2V2
} bat_lvl_t;

/*!
  \brief callback for handling the POF events
          in the modules-subscribers
 */
typedef void (*pof_cb_t)(void);


/*! \brief   Macro for registering a POF event handler.
              Modules that want to get events from this module
              must register the handler using this macro.
 *
 * \details This macro places the handler in a section named "pof_data".
 *
 * \param[in]   _handler    Event handler (@ref pof_cb_t).
 * \param[in]   _priority   Priority of the given handler.
 */
#define POF_HANDLER_REGISTER(_handler, _priority)                               \
    STATIC_ASSERT(_priority < POF_HANDLER_PRIORITY_COUNT);                      \
    NRF_SECTION_SET_ITEM_REGISTER(pof_data, _priority,                          \
         static pof_cb_t const CONCAT_2(_handler, _handler_function)) = (_handler)


//----------------------------------------------------------------------------
//  PUBLIC FUNCTION PROTOTYPES
//----------------------------------------------------------------------------
/*!
  \brief Power Fail Comparator Init function.
 */
void POF_Init(void);

/*!
  \brief Power Fail Comparator Start function.
 */
void POF_Start(void);

/*!
  \brief Power Fail Comparator Stop function.
 */
void POF_Stop(void);

/*!
  \brief Power Fail Comparator Process function.
  \details It should be invoked every main loop
 */
void POF_Process(void);

/*!
  \brief battery level acquire function.
  \return - the current battery level
 */
bat_lvl_t POF_GetBatteryLevel(void);

/*!
  \brief Battery level emulation.
  \details emulation working in parallel with native watching. It means
            Application isn't able so emulate the higher level
            than it really is according to real battery voltage
  \param lvl[in] a desired battery level to force.
  \return  true - if passed level was applyed
 */
bool POF_EmulateLevel(bat_lvl_t lvl);

#ifdef __cplusplus
}
#endif