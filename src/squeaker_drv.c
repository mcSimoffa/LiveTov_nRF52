#include "sdk_common.h"
#include "custom_board.h"
#include "app_error.h"
#include "nrf_assert.h"
#include "nrfx_timer.h"
#include "nrfx_ppi.h"
#include "nrfx_gpiote.h"
#include "app_timer.h"
#include "nrf_mtx.h"
#include "squeaker_drv.h"

#define NRF_LOG_MODULE_NAME   squeker
#define NRF_LOG_LEVEL         3
#include "nrf_log.h"
NRF_LOG_MODULE_REGISTER();

#define NRF_TIMER_INST_NUM    1

//-----------------------------------------------------------------------------
//    Private variables
//-----------------------------------------------------------------------------
static const nrfx_timer_t tone_timer = NRFX_TIMER_INSTANCE(NRF_TIMER_INST_NUM);
static nrf_ppi_channel_t      ppi_ch;
APP_TIMER_DEF(duration_timer);

static uint8_t   curr_note_play;
static uint8_t   notes_total;
static bool isPause;
static bool isBusy;
static bool stop_req;
static const sound_note_t *p_seq;
static nrf_mtx_t  mutex;

//-----------------------------------------------------------------------------
//    Private functionss
//-----------------------------------------------------------------------------
static void dummy_pump_tmr_handler(nrf_timer_event_t event_type, void *p_context)
{
  __asm("nop");
}


//----------------------------------------------------------------------------
static void hw_init(void)
{
  const nrfx_gpiote_out_config_t conf = NRFX_GPIOTE_CONFIG_OUT_TASK_TOGGLE(false);
  nrfx_err_t xerr_code = nrfx_gpiote_out_init(SQUECKER_PIN, &conf);
  APP_ERROR_CHECK(xerr_code);

  const   nrfx_timer_config_t tmr_config =
  {
    .frequency          = NRF_TIMER_FREQ_2MHz,
    .mode               = NRF_TIMER_MODE_TIMER,
    .bit_width          = NRF_TIMER_BIT_WIDTH_32,
    .interrupt_priority = APP_IRQ_PRIORITY_LOWEST,
    .p_context          = NULL,
  };
  xerr_code = nrfx_timer_init(&tone_timer, &tmr_config, dummy_pump_tmr_handler);
  APP_ERROR_CHECK(xerr_code);


  xerr_code = nrfx_ppi_channel_alloc(&ppi_ch);
  APP_ERROR_CHECK(xerr_code);

  xerr_code = nrfx_ppi_channel_assign(ppi_ch,
                                nrfx_timer_compare_event_address_get(&tone_timer, 0),
                                nrfx_gpiote_out_task_addr_get(SQUECKER_PIN));
  APP_ERROR_CHECK(xerr_code);
}


//----------------------------------------------------------------------------
static void hw_deinit(void)
{
  nrfx_timer_uninit(&tone_timer);

  nrfx_err_t xerr_code = nrfx_ppi_channel_free(ppi_ch);
  APP_ERROR_CHECK(xerr_code);

  nrfx_gpiote_out_uninit(SQUECKER_PIN);
}
//----------------------------------------------------------------------------
static void hw_start(void)
{
  nrfx_gpiote_out_task_enable(SQUECKER_PIN);

  ret_code_t ret_code = nrfx_ppi_channel_enable(ppi_ch);
  APP_ERROR_CHECK(ret_code);

  nrfx_timer_enable(&tone_timer);
}

//----------------------------------------------------------------------------
static void hw_stop(void)
{
  nrfx_gpiote_out_task_disable(SQUECKER_PIN);
  nrfx_timer_disable(&tone_timer);
  ret_code_t ret_code = nrfx_ppi_channel_disable(ppi_ch);
  APP_ERROR_CHECK(ret_code);
}

// ---------------------------------------------------------------------------
static void frequency_set(uint16_t freq)
{
  uint32_t cc = nrfx_timer_us_to_ticks(&tone_timer, ROUNDED_DIV(500000, freq));

  nrfx_timer_extended_compare(&tone_timer,
                              NRF_TIMER_CC_CHANNEL0,
                              cc,
                              TIMER_SHORTS_COMPARE0_CLEAR_Msk,
                              false);
}

// ----------------------------------------------------------------------------
static void note_play_start(uint16_t freq, uint16_t duration)
{
  if (freq > 0)
  {
    frequency_set(freq);
    hw_start();
  }
  isPause = freq == 0;

  ret_code_t err_code = app_timer_start(duration_timer, APP_TIMER_TICKS(duration), NULL);
  APP_ERROR_CHECK(err_code);
}


//--------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
static void duration_timer_handler(void *p_context)
{
  if (isBusy == false)
  {
    return;
  }

  if (nrf_mtx_trylock(&mutex))
  {
    NRF_LOG_INFO("Note #%d completed", curr_note_play);
    if (isPause == false)
    {
      hw_stop();
    }
    isPause = false;

    if ((++curr_note_play < notes_total) && (stop_req == false))
    {
      note_play_start(p_seq[curr_note_play].freq, p_seq[curr_note_play].duration);
    }
    else
    {
      hw_deinit();
      stop_req == false;
      isBusy = false;
    }
    nrf_mtx_unlock(&mutex);
  }
}



//-----------------------------------------------------------------------------
//    Extern functions
//-----------------------------------------------------------------------------
void squeker_Init(void)
{
  ret_code_t err_code = app_timer_create(&duration_timer, APP_TIMER_MODE_SINGLE_SHOT, duration_timer_handler);
  APP_ERROR_CHECK(err_code);
  nrf_mtx_init(&mutex);
}

//-----------------------------------------------------------------------------
void squeker_Play(const sound_note_t *p_sequence, uint8_t notes)
{
  if (isBusy)
  {
    squeker_Stop();
  }

  isBusy = true;
  ASSERT(notes > 0);
  hw_init();
  p_seq = p_sequence;
  notes_total = notes;
  curr_note_play = 0;
  note_play_start(p_seq[0].freq, p_seq[0].duration);
}

//-----------------------------------------------------------------------------
void squeker_Stop(void)
{
  if (nrf_mtx_trylock(&mutex))
  {
    ret_code_t err_code = app_timer_stop(duration_timer);
    APP_ERROR_CHECK(err_code);
    if (isBusy)
    {
      hw_stop();
      hw_deinit();
      isBusy = false;
    }
    nrf_mtx_unlock(&mutex);
  }
  else
  {
    ASSERT(false);
  }
}