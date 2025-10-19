#include "sdk_common.h"
#include "app_error.h"
#include "nrfx_clock.h"
#include "boards.h"
#include "app_timer.h"
#include "app_button.h"
#include "nrf_pwr_mgmt.h"
#include "nrf_sdh_ble.h"
#include "nrf_log_ctrl.h"
#include "nrf_log_default_backends.h"
#include "POF.h"
#include "SYS_alive.h"
#include "app_ble.h"
#include "app_services.h"
#include "squeaker_drv.h"
#include "vibro_drv.h"
#include "temperature.h"

#define NRF_LOG_MODULE_NAME main
#include "nrf_log.h"
NRF_LOG_MODULE_REGISTER();


/*! ---------------------------------------------------------------------------
          DEFINES
  --------------------------------------------------------------------------- */

#define BUTTON_DETECTION_DELAY          APP_TIMER_TICKS(50)                     /**< Delay from a GPIOTE event until a button is reported as pushed (in number of timer ticks). */

#define DEAD_BEEF                       0xDEADBEEF                              /**< Value used as error code on stack dump, can be used to identify stack location on stack unwind. */

#define DISCONNECT_LED_INDICATION_MS    1000




/*! ---------------------------------------------------------------------------
          LOCAL VARIABLES
  --------------------------------------------------------------------------- */
#define LED_ARRAY {{BLUE_LED, true}, {GREEN_LED, true}}
//LEDS_DEF(ob_leds, LED_ARRAY, 2, CHARGE_PUMP, 1);
APP_TIMER_DEF(led_timer);

static const sound_note_t hello_sound[] =
{
  {50, 1047},
  {00, 0},
  {50, 1109},
  {50, 0},
  {50, 1175},
};


static const sound_note_t connect_sound[] =
{
  {40, 1200},
  {32, 1272},
  {25, 1348},
  {20, 1429},
  {16, 1514},
  {13, 1605},
};

static const sound_note_t disconnect_sound[] =
{
  {20, 1200},
  {25, 1071},
  {31, 956},
  {39, 854},
  {48, 762},
};


/*! ---------------------------------------------------------------------------
          PRIVATE FUNCTIONS
  --------------------------------------------------------------------------- */
/*! \brief Handle events from led timer.
 *
 * \param[in]   p_context   function to excute in event handler.
 */
static void led_timer_handler(void * p_context)
{
  typedef void (*handler_t)(void);
  handler_t handler = (handler_t)p_context;
  handler();
}


//------------------------------------------------------------------------------
static void ClkEventHandler(nrfx_clock_evt_type_t event)
{
  NRF_LOG_INFO("%s event %d", __func__, event);
}


/*! \brief Function for the Timer initialization.
 *
 * \details Initializes the timer module.
 */
static void timers_init(void)
{
  ret_code_t err_code;
#ifdef DISABLE_SD
  err_code = nrfx_clock_init(ClkEventHandler);
  APP_ERROR_CHECK(err_code);
  nrfx_clock_enable();
  nrfx_clock_lfclk_start();
#endif
  // Initialize timer module, making it use the scheduler
  err_code = app_timer_init();
  APP_ERROR_CHECK(err_code);

  err_code = app_timer_create(&led_timer,
                              APP_TIMER_MODE_SINGLE_SHOT,
                              led_timer_handler);
  APP_ERROR_CHECK(err_code);
}


static void findme_led_off()
{
  //led_off(&ob_leds, BLUE_LED);
}


/*! \brief Function for handling events from the button handler module.
 *
 * \param[in] pin_no        The pin that the event applies to.
 * \param[in] button_action The button action (press/release).
 */
static void button_event_handler(uint8_t pin_no, uint8_t button_action)
{
  ret_code_t err_code;

  //if (pin_no == SIDE_SWITCH)
  //{
  //  NRF_LOG_DEBUG("Button state %d", button_action);
  //  if (button_action == APP_BUTTON_PUSH)
  //  {
  //    advertising_start();
  //    //sampler_powerOn();  //TODO for test
  //  }
  //  else
  //  {
  //    advertising_stop();
  //    //sampler_powerOff(); //TODO for test
  //  }
  //}
}


/*! \brief Function for initializing the button handler module.
 */
static void buttons_init(void)
{
  ret_code_t err_code;

  //The array must be static because a pointer to it will be saved in the button handler module.
  static app_button_cfg_t buttons[] =
  {
      {SIDE_SWITCH, APP_BUTTON_ACTIVE_LOW, NRF_GPIO_PIN_NOPULL, button_event_handler},
  };

  err_code = app_button_init(buttons, ARRAY_SIZE(buttons),
                             BUTTON_DETECTION_DELAY);
  APP_ERROR_CHECK(err_code);
}

// -----------------------------------------------------------------------------
static void log_init(void)
{
  ret_code_t err_code = NRF_LOG_INIT(NULL);
  APP_ERROR_CHECK(err_code);

  NRF_LOG_DEFAULT_BACKENDS_INIT();
}


/*! \brief Function for initializing power management.
 */
static void power_management_init(void)
{
  ret_code_t err_code;
  err_code = nrf_pwr_mgmt_init();
  APP_ERROR_CHECK(err_code);
}



/*! \brief Callback function for asserts in the SoftDevice.
 *
 * \details This function will be called in case of an assert in the SoftDevice.
 *
 * \warning This handler is an example only and does not fit a final product. You need to analyze
 *          how your product is supposed to react in case of Assert.
 * \warning On assert from the SoftDevice, the system can only recover on reset.
 *
 * \param[in] line_num   Line number of the failing ASSERT call.
 * \param[in] file_name  File name of the failing ASSERT call.
 */
void assert_nrf_callback(uint16_t line_num, const uint8_t *p_file_name)
{
    app_error_handler(DEAD_BEEF, line_num, p_file_name);
}


// -----------------------------------------------------------------------------
static void ble_evt_handler(ble_evt_t const * p_ble_evt, void * p_context)
{
  switch (p_ble_evt->header.evt_id)
  {
    case BLE_GAP_EVT_CONNECTED:
      squeker_Play(connect_sound, ARRAY_SIZE(connect_sound));
      break;

    case BLE_GAP_EVT_DISCONNECTED:
      squeker_Play(disconnect_sound, ARRAY_SIZE(disconnect_sound));
      break;

    default:
        break;
  }
}
NRF_SDH_BLE_OBSERVER(m_ble_observer, 3, ble_evt_handler, NULL);



/*! \brief Function for application main entry.
 */
int main(void)
{
  // Initialize.
  log_init();
  timers_init();
  buttons_init();
  //led_init(&ob_leds);   /*! \Note: after buttons_init bacause button_init() initializes gpiote module */
  power_management_init();
  POF_Init();
  squeker_Init();
  vibro_Init();

  app_ble_init();
  app_services_init();
  temperature_Init();

  ret_code_t err_code = app_button_enable();
  APP_ERROR_CHECK(err_code);

  app_ble_start();

  // Start execution.
  squeker_Play(hello_sound, ARRAY_SIZE(hello_sound));
  NRF_LOG_INFO("Live Toy");

  for (;;)
  {
    POF_Process();
    temperature_Process();
    if ((NRF_LOG_PROCESS() == false) && PWR_CheckSleepEn())
    {
      nrf_pwr_mgmt_run();
    }
  }
}