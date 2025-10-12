/*! \file led.h
 *
 * \brief led control module
 */

#ifndef LED_H
#define LED_H

#ifdef __cplusplus
extern "C" {
#endif
#include "sdk_common.h"
#include "app_error.h"
#include "nrfx_timer.h"
#include "nrfx_ppi.h"

typedef struct
{
  uint8_t pin;
  bool    active_high;
} led_cell_t;

typedef struct
{
  uint32_t      led_mask;
  led_cell_t    *p_leds;
  uint8_t       amount;
  uint8_t       charge_pum_pin;
  nrfx_timer_t  pump_tmr;
  nrf_ppi_channel_t  ppi_pump;
} led_t;


#define LEDS_DEF(_name, _array, _amount, _charge_pump_pin, _timer_intance)  \
STATIC_ASSERT(_amount > 0, "At least one LEDs should be");                  \
static led_t _name=                                                         \
{                                                                           \
  .p_leds = (led_cell_t*)&(led_cell_t[_amount])_array,                      \
  .amount = _amount,                                                        \
  .charge_pum_pin = _charge_pump_pin,                                       \
  .pump_tmr = NRFX_TIMER_INSTANCE(_timer_intance),                          \
}

void led_init(led_t *p_led);

ret_code_t led_on(led_t *p_led, uint32_t pin);

ret_code_t led_off(led_t *p_led, uint32_t pin);

void led_off_all(led_t *p_led);



#ifdef __cplusplus
}
#endif

#endif /* LED_H */