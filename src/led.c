#include "nrf_assert.h"
#include "boards.h"
#include "nrfx_gpiote.h"
#include "led.h"


#define NRF_LOG_MODULE_NAME led
#include "nrf_log.h"
NRF_LOG_MODULE_REGISTER();

#define TIM_DIVIDER_FOR_8KHZ    (1000 / 8)    ///< defines the charge pump frequency

//-----------------------------------------------------------------------------
static void dummy_pump_tmr_handler(nrf_timer_event_t event_type, void *p_context)
{
  __asm("nop");
}

//----------------------------------------------------------------------------
static void charge_pump_start(led_t *p_led_arr)
{
  nrfx_gpiote_out_task_enable(p_led_arr->charge_pum_pin);

  ret_code_t err_code = nrfx_ppi_channel_enable(p_led_arr->ppi_pump);
  APP_ERROR_CHECK(err_code);

  nrfx_timer_enable(&p_led_arr->pump_tmr);
}

//----------------------------------------------------------------------------
static void charge_pump_stop(led_t *p_led_arr)
{
  nrfx_timer_disable(&p_led_arr->pump_tmr);
  nrfx_gpiote_out_task_disable(p_led_arr->charge_pum_pin);

  ret_code_t err_code = nrfx_ppi_channel_disable(p_led_arr->ppi_pump);
  APP_ERROR_CHECK(err_code);
}

//----------------------------------------------------------------------------
void led_init(led_t *p_led_arr)
{
  ret_code_t err_code;
  const nrfx_gpiote_out_config_t conf = NRFX_GPIOTE_CONFIG_OUT_TASK_TOGGLE(false);
  const   nrfx_timer_config_t tmr_config =
  {
    .frequency          = NRF_TIMER_FREQ_2MHz,
    .mode               = NRF_TIMER_MODE_TIMER,
    .bit_width          = NRF_TIMER_BIT_WIDTH_8,
    .interrupt_priority = APP_IRQ_PRIORITY_LOWEST,
    .p_context          = NULL,
  };

  err_code = nrfx_gpiote_out_init(p_led_arr->charge_pum_pin, &conf);
  APP_ERROR_CHECK(err_code);

  err_code = nrfx_timer_init(&p_led_arr->pump_tmr, &tmr_config, dummy_pump_tmr_handler);
  APP_ERROR_CHECK(err_code);

  nrfx_timer_extended_compare(&p_led_arr->pump_tmr,
                              NRF_TIMER_CC_CHANNEL0,
                              TIM_DIVIDER_FOR_8KHZ,
                              TIMER_SHORTS_COMPARE0_CLEAR_Msk,
                              false);

  err_code = nrfx_ppi_channel_alloc(&p_led_arr->ppi_pump);
  APP_ERROR_CHECK(err_code);

  err_code = nrfx_ppi_channel_assign(p_led_arr->ppi_pump,
                                nrfx_timer_compare_event_address_get(&p_led_arr->pump_tmr, 0),
                                nrfx_gpiote_out_task_addr_get(p_led_arr->charge_pum_pin));
  APP_ERROR_CHECK(err_code);

  for (uint8_t i=0; i<p_led_arr->amount; i++)
  {
    nrf_gpio_cfg_output(p_led_arr->p_leds[i].pin);
    nrf_gpio_pin_write(p_led_arr->p_leds[i].pin,
                       p_led_arr->p_leds[i].active_high ? 0 : 1);
  }
}

//----------------------------------------------------------------------------
ret_code_t led_on(led_t *p_led_arr, uint32_t pin)
{
  if (pin >= P0_PIN_NUM)
  {
    return NRF_ERROR_NOT_FOUND;
  }

  for (uint8_t i=0; i<p_led_arr->amount; i++)
  {
    if (pin == p_led_arr->p_leds[i].pin)
    {
      if (p_led_arr->led_mask == 0)
      {
        charge_pump_start(p_led_arr);
      }
      nrf_gpio_pin_write(pin, p_led_arr->p_leds[i].active_high ? 1 : 0);
      p_led_arr->led_mask |= (0x01 << i);
      return NRF_SUCCESS;
    }
  }
  return NRF_ERROR_NOT_FOUND;
}

//----------------------------------------------------------------------------
ret_code_t led_off(led_t *p_led_arr, uint32_t pin)
{
  if (pin >= P0_PIN_NUM)
  {
    return NRF_ERROR_NOT_FOUND;
  }

  for (uint8_t i=0; i<p_led_arr->amount; i++)
  {
    if (pin == p_led_arr->p_leds[i].pin)
    {
      nrf_gpio_pin_write(pin, p_led_arr->p_leds[i].active_high ? 0 : 1);
      p_led_arr->led_mask &= ~(0x01 << i);
      if (p_led_arr->led_mask == 0)
      {
        charge_pump_stop(p_led_arr);
      }
      return NRF_SUCCESS;
    }
  }
  return NRF_ERROR_NOT_FOUND;
}

//----------------------------------------------------------------------------
void led_off_all(led_t *p_led_arr)
{
  for (uint8_t i=0; i<p_led_arr->amount; i++)
  {
    nrf_gpio_pin_write(p_led_arr->p_leds[i].pin,
                       p_led_arr->p_leds[i].active_high ? 0 : 1);
  }
}

