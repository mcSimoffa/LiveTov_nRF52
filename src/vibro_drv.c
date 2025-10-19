#include "sdk_common.h"
#include "custom_board.h"
#include "app_error.h"
#include "nrf_gpio.h"
#include "app_timer.h"
#include "POF.h"

#include "vibro_drv.h"

#define NRF_LOG_MODULE_NAME   vibro
#define NRF_LOG_LEVEL         3
#include "nrf_log.h"
NRF_LOG_MODULE_REGISTER();

#define NRF_TIMER_INST_NUM    1

//-----------------------------------------------------------------------------
//    Private variables
//-----------------------------------------------------------------------------
APP_TIMER_DEF(duration_timer);

static bool isBusy;


//-----------------------------------------------------------------------------
//    Private functionss
//-----------------------------------------------------------------------------
static void turn_on(void)
{
  nrf_gpio_pin_clear(VIBRO_MOTOR_PIN);
  nrf_gpio_cfg_output(VIBRO_MOTOR_PIN);
}

//-----------------------------------------------------------------------------
static void turn_off(void)
{
  nrf_gpio_cfg_input(VIBRO_MOTOR_PIN, NRF_GPIO_PIN_PULLUP);
}


//-----------------------------------------------------------------------------
static void pof_cb(void)
{
  if (POF_GetBatteryLevel() >= BAT_LVL_2V2)
  {
    turn_on();
  }
}
POF_HANDLER_REGISTER(pof_cb, 0);


//-----------------------------------------------------------------------------
static void duration_timer_handler(void *p_context)
{
  turn_off();
}


//-----------------------------------------------------------------------------
//    Extern functions
//-----------------------------------------------------------------------------
void vibro_Init(void)
{
  ret_code_t err_code = app_timer_create(&duration_timer, APP_TIMER_MODE_SINGLE_SHOT, duration_timer_handler);
  APP_ERROR_CHECK(err_code);
  turn_off();
}

//-----------------------------------------------------------------------------
void vibro_Run(uint32_t duration_ms)
{
  if (POF_GetBatteryLevel() < BAT_LVL_2V2)
  {
    turn_on();
    ret_code_t err_code = app_timer_start(duration_timer, APP_TIMER_TICKS(duration_ms), NULL);
    APP_ERROR_CHECK(err_code);
  }
}

//-----------------------------------------------------------------------------
void vibro_Stop(void)
{
  ret_code_t err_code = app_timer_stop(duration_timer);
  APP_ERROR_CHECK(err_code);
  turn_off();
}