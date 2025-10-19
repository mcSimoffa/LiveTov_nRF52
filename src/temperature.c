#include "sdk_common.h"
#include "nrf_soc.h"
#include "app_timer.h"

#include "temperature.h"


#define NRF_LOG_MODULE_NAME   temp
#define NRF_LOG_LEVEL         3
#include "nrf_log.h"
NRF_LOG_MODULE_REGISTER();

#define POLL_TIME       APP_TIMER_TICKS(30000)
#define OFFSET_CORRECTION     (-7)    // in 0.25C units


//------------------------------------------------------------------------------
//    Private variables
//------------------------------------------------------------------------------
// Create section "tempr_data".
NRF_SECTION_SET_DEF(tempr_data, temperature_cb_t, TEMPR_HANDLER_PRIORITY_COUNT);

APP_TIMER_DEF(duration_timer);
static bool on_timer_event;
static int16_t  temp_cache = NO_TEMP_VAL;


//------------------------------------------------------------------------------
//    Private functions
//------------------------------------------------------------------------------
static void duration_timer_handler(void *p_context)
{
  on_timer_event = true;
}


//----------------------------------------------------------------------
static void event_report(void)
{
  nrf_section_iter_t   handlers_iter;
  nrf_section_iter_init(&handlers_iter, &tempr_data);
   // Executing all callbacks.
    for (; nrf_section_iter_get(&handlers_iter) != NULL;
          nrf_section_iter_next(&handlers_iter))
  {
    temperature_cb_t *p_handler = (temperature_cb_t*) nrf_section_iter_get(&handlers_iter);
    NRF_LOG_DEBUG("%s: Handler 0x%p invoking", __func__, (uint32_t)*p_handler);
    (*p_handler)(temp_cache);
  }
}


//------------------------------------------------------------------------------
//    Extern functions
//------------------------------------------------------------------------------
void temperature_Init(void)
{
  ret_code_t err_code = app_timer_create(&duration_timer, APP_TIMER_MODE_REPEATED, duration_timer_handler);
  APP_ERROR_CHECK(err_code);
  err_code = app_timer_start(duration_timer, POLL_TIME, NULL);
  APP_ERROR_CHECK(err_code);
  on_timer_event = true;
}


//------------------------------------------------------------------------------
void temperature_Process(void)
{
  if (on_timer_event)
  {
    int32_t temp;
    on_timer_event = false;
    sd_temp_get(&temp);
    temp += OFFSET_CORRECTION;
    NRF_LOG_INFO("Temperature: %d.%u", temp >> 2, (temp % 4) * 25);
    temp_cache = (int16_t)temp;
    event_report();
  }
}

//------------------------------------------------------------------------------
int16_t temperature_GetTemp(void)
{
  return temp_cache;
}