#pragma once

#include <nrfx_saadc.h>
#include "nrf_section_iter.h"

#define ADC_HANDLER_PRIORITY_COUNT    3

typedef enum
{
  ADC_TASK_BATT_MEA,
  ADC_TOTAL_TASKS,
} adc_task_t;

#define ADC_TASK_TYPE_STR() \
{                           \
  "ADC_TASK_BATT_MEA",      \
}

typedef enum
{
  ADC_EVENT_START,
  ADC_EVENT_SAMPLE,
  ADC_EVENT_STOP,
} adc_event_type_t;

#define ADC_EVENT_TYPE_STR()\
{                           \
  "ADC_EVENT_START",        \
  "ADC_EVENT_SAMPLE",       \
  "ADC_EVENT_STOP",         \
}

typedef struct
{
  adc_task_t        task;
  adc_event_type_t  type;
  nrf_saadc_value_t sample; /*! valid only for \ref  ADC_EVENT_SAMPLE */
} adc_event_t;

/*!
  \brief callback for handling the events from ADC module
          in the modules-subscribers
 */
typedef void (*adc_cb_t)(adc_event_t adc_event);


/*! \brief   Macro for registering an ADC event handler. Modules that want to get events
 *          from this module must register the handler using this macro.
 *  \important Event handler is invoked in ADC interrupt context.
 *
 * \details This macro places the handler in a section named "adc_evt_data".
 *
 * \param[in]   _handler    Event handler (\ref adc_cb_t).
 * \param[in]   _priority   Priority of the given handler.
 */
#define ADC_HANDLER_REGISTER(_handler, _priority)                               \
    STATIC_ASSERT(_priority < ADC_HANDLER_PRIORITY_COUNT);                      \
    NRF_SECTION_SET_ITEM_REGISTER(adc_evt_data, _priority,                      \
     static adc_cb_t const CONCAT_2(_handler, _handler_function)) = (_handler)

void ADC_Startup(void);

bool ADC_Start(adc_task_t adc_task);

void ADC_Stop(void);
