
#include <string.h>
#include "custom_board.h"
#include "LED.h"
#include "sdk_errors.h"
#include "nrf_delay.h"
#include <nrfx_gpiote.h>
#include <nrfx_pwm.h>

#define NRF_LOG_MODULE_NAME   LED
#define NRF_LOG_LEVEL         3
#include "nrf_log.h"


#define TOP_VALUE           1000  // range for PWM hardware

// Breathing parameters
#define PWM_STEPS             (1000000 / TOP_VALUE) //@ 1MHz of PWM clock

//Flashing parameters
#define SPLASH_TIME_MS      200
#define SPLASH_PAUSE_MS     200

typedef void(*pwm_handler_t)(nrfx_pwm_evt_type_t event_type);

typedef struct
{
  uint8_t     active_led;
  bool        isChPumpActive;
  bool        isLedsActive;
} led_ctx_t;


static nrfx_pwm_t led_pwm   = NRFX_PWM_INSTANCE(0);
static nrfx_pwm_t pump_pwm  = NRFX_PWM_INSTANCE(1);


static uint8_t led_pin_arr[4] =
{
  GREEN_LED,
  BLUE_LED,
};

static nrf_pwm_values_common_t      pump_values;
static nrf_pwm_values_common_t      light_value; // This is inversely proportional to the brightness.
static nrf_pwm_values_common_t      light_value_gr[16] = {0, 0x8000, 0x8000, 0x8000, 0x8000, 0, 0x8000, 0x8000, 
                                                          0x8000, 0x8000, 0, 0x8000, 0x8000, 0x8000, 0x8000, 0};

static const uint16_t brightness[LED_MAX] = {70, 70, 70, 70};
static led_ctx_t led_ctx;

static nrf_pwm_sequence_t const    light_sequence =
{
    .values.p_common = &light_value,
    .length          = NRF_PWM_VALUES_LENGTH(light_value),
    .repeats         = 1,
    .end_delay       = 0
};

static nrf_pwm_sequence_t const    light_sequence_gr =
{
    .values.p_common = light_value_gr,
    .length          = NRF_PWM_VALUES_LENGTH(light_value_gr),
    .repeats         = 1,
    .end_delay       = 0
};

static nrf_pwm_sequence_t const    pump_sequence =
{
    .values.p_common = &pump_values,
    .length          = NRF_PWM_VALUES_LENGTH(pump_values),
    .repeats         = 1,
    .end_delay       = 0
};


//----------------------------------------------------------------------------
// Public functions
//----------------------------------------------------------------------------
void LED_Init(void)
{
  memset((void*)&led_ctx, 0, sizeof(led_ctx_t)); 
  nrf_gpio_cfg_output(CHARGE_PUMP_PIN);
  nrf_gpio_pin_clear(CHARGE_PUMP_PIN);
  set_all_pins_low();
}

//----------------------------------------------------------------------------
void LED_Set(led_color_t color, led_mode_t mode)
{
  ret_code_t errcode;
  nrf_pwm_clk_t base_clock;
  pwm_handler_t pwm_handler = NULL;
    
  CHK_ASSERT(color < LED_MAX);  

  LED_Stop();  

  switch (mode)
  {
    case LED_MODE_BREATHING:
      base_clock = NRF_PWM_CLK_1MHz;
      pwm_handler = pwm_breathe_handler;      
      light_value = 0x8000;  //We use inverted pin on startup to prevent parasitic splash before fade in
      break;

    case LED_MODE_FLASHING:
      base_clock = NRF_PWM_CLK_1MHz;
      pwm_handler = pwm_blink_handler;      
      light_value = get_pwm_for_color(color);
      break;

    case LED_MODE_ON:
      base_clock = NRF_PWM_CLK_1MHz;      
      light_value = get_pwm_for_color(color);
      break;

    case LED_MODE_OFF:
      return;
    
    default:
      CHK_ASSERT(false);
  }

  nrfx_pwm_config_t led_config =
  {
    .output_pins = {led_pin_arr[color], NRFX_PWM_PIN_NOT_USED, NRFX_PWM_PIN_NOT_USED, NRFX_PWM_PIN_NOT_USED},
    .irq_priority = APP_IRQ_PRIORITY_LOWEST,
    .base_clock = base_clock,
    .count_mode = NRF_PWM_MODE_UP,
    .top_value = TOP_VALUE,
    .load_mode = NRF_PWM_LOAD_COMMON,
    .step_mode = NRF_PWM_STEP_AUTO
  };

  led_ctx.active_led = (uint8_t)(0x01 << color);
  led_ctx.isLedsActive = true;

  errcode = nrfx_pwm_init(&led_pwm, &led_config, pwm_handler);
  CHK_ASSERT(errcode == NRFX_SUCCESS);
  
  (void)nrfx_pwm_simple_playback(&led_pwm, &light_sequence, 1, NRFX_PWM_FLAG_LOOP);  
  
  enable_charge_pump();  
}

//----------------------------------------------------------------------------

void LED_SetAll(void)
{
  ret_code_t errcode;
  uint16_t top_value = 125;  
    
  LED_Stop();
 
  nrfx_pwm_config_t led_config =
  {
    .output_pins = {led_pin_arr[0], led_pin_arr[1], led_pin_arr[2], led_pin_arr[3]},
    .irq_priority = APP_IRQ_PRIORITY_LOWEST,
    .base_clock = NRF_PWM_CLK_1MHz,
    .count_mode = NRF_PWM_MODE_UP,
    .top_value = top_value,
    .load_mode = NRF_PWM_LOAD_INDIVIDUAL,
    .step_mode = NRF_PWM_STEP_AUTO
  };

  errcode = nrfx_pwm_init(&led_pwm, &led_config, NULL);
  CHK_ASSERT(errcode == NRFX_SUCCESS);

  (void)nrfx_pwm_simple_playback(&led_pwm, &light_sequence_gr, 1, NRFX_PWM_FLAG_LOOP);  
  
  enable_charge_pump();
  
  led_ctx.isLedsActive = true;
  led_ctx.active_led = 0;
  for(uint8_t i = 0; i < LED_MAX; i++)
  {
    led_ctx.active_led |= 0x01 << i;
  }
}

//----------------------------------------------------------------------------
void LED_Stop(void) 
{
  if (led_ctx.isLedsActive) 
  {
    bool succeed = nrfx_pwm_stop(&led_pwm, true);
    CHK_ASSERT(succeed);
    
    nrfx_pwm_uninit(&led_pwm);
    disable_charge_pump();
    set_all_pins_low();

    led_ctx.active_led = 0;
    led_ctx.isLedsActive = false;
  }    
}

//----------------------------------------------------------------------------

bool LED_Get(led_color_t color)
{
  if(led_ctx.isLedsActive)
  {
    return (led_ctx.active_led & (0x01 << color));
  }    
  else
    return false;  
}

//----------------------------------------------------------------------------

void LED_ResetSequence(void)
{
  for(uint8_t i = 0; i < 5; i++)
  {    
    LED_Stop();
    nrf_delay_ms(SPLASH_PAUSE_MS);
    LED_SetAll();
    nrf_delay_ms(SPLASH_TIME_MS);
  }
  LED_Stop();
}

//----------------------------------------------------------------------------

void LED_Panic(uint8_t cycles)
{
  for(uint8_t i = 0; i < cycles; i++)
  {
    LED_SetAll();
    nrf_delay_ms(200);
    LED_Stop();
    nrf_delay_ms(400);
  }  
}

//----------------------------------------------------------------------------
// Private functions
//----------------------------------------------------------------------------

static void pwm_breathe_handler(nrfx_pwm_evt_type_t event_type)
{
  static uint16_t cnt = 0;
  uint16_t br;

  if(event_type == NRFX_PWM_EVT_FINISHED)
  {
    if(cnt & 0x8000)  //down breath
    {
      cnt--;
      if((cnt & 0x7FFF) == 0)
        cnt = 0;
    }
    else
    {
      cnt++;
      if(cnt >= PWM_STEPS)
        cnt |= 0x8000;
    }
    br = (brightness[get_active_color()] * m_gamma[(cnt & 0x7FFF) / 4]) / 255;
    light_value = (TOP_VALUE * br / 100) | 0x8000;
  }
  else if(event_type == NRFX_PWM_EVT_STOPPED)
  {
    cnt = 0;
  }  
}

//----------------------------------------------------------------------------
static void pwm_blink_handler(nrfx_pwm_evt_type_t event_type)
{
  static uint16_t cnt = 0;  

  if (event_type == NRFX_PWM_EVT_FINISHED) 
  {
    if (cnt & 0x8000) // pause
    {
      light_value = TOP_VALUE;
      cnt++;
      if ((cnt & 0x7FFF) >= (SPLASH_PAUSE_MS * 1000) / TOP_VALUE) //1000 means 1MHz PWM clock
        cnt = 0;
    } 
    else 
    {
      light_value = get_pwm_for_color( get_active_color() );
      cnt++;
      if (cnt >= (SPLASH_TIME_MS * 1000) / TOP_VALUE)  //1000 means 1MHz PWM clock
        cnt = 0x8000;
    }
  }
  else if(event_type == NRFX_PWM_EVT_STOPPED)
  {
    cnt = 0;
  }  
}

//-----------------------------------------------------------------------------
static void set_all_pins_low(void)
{
  for (uint8_t i = 0; i < 4; i++)
  {
    nrf_gpio_cfg_output(led_pin_arr[i]);
    nrf_gpio_pin_clear(led_pin_arr[i]);
  }
}

//----------------------------------------------------------------------------
static void enable_charge_pump(void)
{
  nrfx_pwm_config_t pump_config =
  {
    .output_pins = {CHARGE_PUMP_PIN, NRFX_PWM_PIN_NOT_USED, NRFX_PWM_PIN_NOT_USED, NRFX_PWM_PIN_NOT_USED},
    .irq_priority = APP_IRQ_PRIORITY_LOWEST,
    .base_clock = NRF_PWM_CLK_250kHz,
    .count_mode = NRF_PWM_MODE_UP,
    .top_value = 31,  //250/(31) = 8,06kHz
    .load_mode = NRF_PWM_LOAD_COMMON,
    .step_mode = NRF_PWM_STEP_AUTO
  };

  ret_code_t errcode = nrfx_pwm_init(&pump_pwm, &pump_config, NULL);
  CHK_ASSERT(errcode == NRFX_SUCCESS);

  nrf_gpio_cfg(
        CHARGE_PUMP_PIN,
        NRF_GPIO_PIN_DIR_OUTPUT,
        NRF_GPIO_PIN_INPUT_DISCONNECT,
        NRF_GPIO_PIN_NOPULL,
        NRF_GPIO_PIN_H0H1,
        NRF_GPIO_PIN_NOSENSE);
  
  pump_values = pump_config.top_value / 2;
  (void)nrfx_pwm_simple_playback(&pump_pwm, &pump_sequence, 1, NRFX_PWM_FLAG_LOOP);
}

//----------------------------------------------------------------------------
static void disable_charge_pump(void)
{
  bool succeed = nrfx_pwm_stop(&pump_pwm, true);
  CHK_ASSERT(succeed);
  
  nrfx_pwm_uninit(&pump_pwm);
  nrf_gpio_pin_clear(CHARGE_PUMP_PIN);
}

//----------------------------------------------------------------------------

static uint16_t get_pwm_for_color(led_color_t color)
{
  CHK_ASSERT(color < LED_MAX);
  return (TOP_VALUE * (100 - brightness[color])) / 100;
}

//----------------------------------------------------------------------------

static led_color_t get_active_color(void)
{
  uint8_t color;
  uint8_t led = led_ctx.active_led;

  for (color = 0; color < LED_MAX; color++) 
  {
    if (led & 0x01)
      break;
    led = led >> 1;
  }

  return color;
}