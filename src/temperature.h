#pragma once

#include "nrf_section_iter.h"

#define TEMPR_HANDLER_PRIORITY_COUNT      3
#define NO_TEMP_VAL                       INT16_MIN


#ifdef __cplusplus
extern "C" {
#endif



/*!
  \brief callback for handling the temperature events
          in the modules-subscribers
 */
typedef void (*temperature_cb_t)(int16_t tempr);


/*! \brief   Macro for registering a temperature measurement event handler.
              Modules that want to get events from this module
              must register the handler using this macro.
 *
 * \details This macro places the handler in a section named "tempr_data".
 *
 * \param[in]   _handler    Event handler (@ref temperature_cb_t).
 * \param[in]   _priority   Priority of the given handler.
 */
#define TEMPERATURE_MEA_HANDLER_REGISTER(_handler, _priority)                     \
    STATIC_ASSERT(_priority < TEMPR_HANDLER_PRIORITY_COUNT);                      \
    NRF_SECTION_SET_ITEM_REGISTER(tempr_data, _priority,                          \
         static temperature_cb_t const CONCAT_2(_handler, _handler_function)) = (_handler)



void temperature_Init(void);

void temperature_Process(void);

int16_t temperature_GetTemp(void);

#ifdef __cplusplus
}
#endif