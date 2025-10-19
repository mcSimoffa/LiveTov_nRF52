#include "sdk_common.h"
#include "ADC.h"
#include "POF.h"

#include "battery.h"

#define NRF_LOG_MODULE_NAME     battery
#define NRF_LOG_LEVEL           3
#include "nrf_log.h"
NRF_LOG_MODULE_REGISTER();

//------------------------------------------------------------------------------
//    Private  variables
//------------------------------------------------------------------------------
static batt_voltage_callback_t callback;


//------------------------------------------------------------------------------
//    Private  functions
//------------------------------------------------------------------------------
// v_ref    = 0.6
// adc_gain = 1/6
// adc_conv = 256/v_ref
// Full range = vref/adc_gain = 3600mV
// Vbatt[mV] = 3600 / 256 * sample
// Vbatt[mV] = 225 / 16 * sample
//------------------------------------------------------------------------------
static uint16_t AdcToMilivolt(nrf_saadc_value_t adc)
{
  uint16_t val = MAX(0, adc);
  return adc * 225 / 16;
}

//------------------------------------------------------------------------------
static void adc_cb(adc_event_t adc_event)
{
  if ((adc_event.task == ADC_TASK_BATT_MEA)
    && (adc_event.type == ADC_EVENT_SAMPLE)
    && callback)
  {
    NRF_LOG_INFO("Sample %d", adc_event.sample);
    callback(AdcToMilivolt(adc_event.sample), POF_GetBatteryLevel());
    callback = NULL;
  }
}
ADC_HANDLER_REGISTER(adc_cb, 1);




//------------------------------------------------------------------------------
//    Extern  functions
//------------------------------------------------------------------------------
void battery_Startup(void)
{
  ADC_Startup();
}



bool battery_get_voltage(batt_voltage_callback_t cb)
{
  if (ADC_Start(ADC_TASK_BATT_MEA) == false)
  {
    cb(INVALID_BATT_VOLTAGE, POF_GetBatteryLevel());
    return false;
  }
  callback = cb;
  return true;
}