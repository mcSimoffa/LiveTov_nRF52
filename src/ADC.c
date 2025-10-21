#include "sdk_common.h"
#include "sdk_errors.h"
#include "nrfx_saadc.h"
#include "nrfx_ppi.h"
#include "nrfx_timer.h"
#include "nrf_mtx.h"

#include "ADC.h"


#define NRF_LOG_MODULE_NAME     ADC
#define NRF_LOG_LEVEL           4

#include "nrf_log.h"
NRF_LOG_MODULE_REGISTER(); 


#define ADC_TIMER_INST        2
#define BUFFER_SIZE           1
#define BUFFER_COUNT          2

typedef struct
{
  nrf_saadc_gain_t        gain;
  nrf_saadc_reference_t   reference;
  nrf_saadc_acqtime_t     acq_time;
  nrf_saadc_resolution_t  resolution;
  nrf_saadc_oversample_t  oversample;
  nrf_saadc_input_t       pin;
  uint32_t                samplerate;
} adc_task_config_t;



//------------------------------------------------------------------------------
//    Private variables
//------------------------------------------------------------------------------
// Create section "pwr_evt_data".
NRF_SECTION_SET_DEF(adc_evt_data, adc_cb_t, ADC_HANDLER_PRIORITY_COUNT);



/*! \note the order of elements are agree with \ref adc_task_t
*/
static const adc_task_config_t adc_task_config[] =
{
  // For battery measurement
  {
    .gain       = NRF_SAADC_GAIN1_6,
    .reference  = NRF_SAADC_REFERENCE_INTERNAL,
    .acq_time   = NRF_SAADC_ACQTIME_40US,
    .resolution = NRF_SAADC_RESOLUTION_8BIT,
    .oversample = NRF_SAADC_OVERSAMPLE_256X,
    .pin        = NRF_SAADC_INPUT_VDD,
    .samplerate = 0,
  },
};

static const char *adc_event_str[] = ADC_EVENT_TYPE_STR();
static const char *adc_task_str[]   = ADC_TASK_TYPE_STR();

static const nrfx_timer_t hw_timer = NRFX_TIMER_INSTANCE(ADC_TIMER_INST);
static nrf_ppi_channel_t  ppi_channel;

static nrf_saadc_value_t buffer[BUFFER_COUNT][BUFFER_SIZE];
static adc_task_t task;
static nrf_mtx_t mutex;
static bool is_working;
static bool stop_flag;

//------------------------------------------------------------------------------
//    Private functions
//------------------------------------------------------------------------------
static void event_reporter(adc_task_t task, adc_event_type_t type, nrf_saadc_value_t sample)
{
  NRF_LOG_DEBUG("ADC event. %s  %s, Sample=%d", adc_task_str[task], adc_event_str[type], sample);
  nrf_section_iter_t   handlers_iter;    // handlers iterator.
  nrf_section_iter_init(&handlers_iter, &adc_evt_data);
  
  const adc_event_t event =
  {
    .task = task,
    .type = type,
    .sample = sample,
  };
  // Executing all callbacks.
  for (; nrf_section_iter_get(&handlers_iter) != NULL;
        nrf_section_iter_next(&handlers_iter))
  {
    adc_cb_t *p_handler = (adc_cb_t*) nrf_section_iter_get(&handlers_iter);
    (*p_handler)(event);
  }
}

//------------------------------------------------------------------------------
static nrf_saadc_value_t *get_buffer(void)
{
  static uint8_t num = 0;
  nrf_saadc_value_t *retval = &buffer[num][0];
  NRF_LOG_DEBUG("Buffer #%d provided", num);
  num = (num + 1) % BUFFER_COUNT;
  return retval;
}

//----------------------------------------------------------------------------
static void sampling_stop(void)
{
  nrfx_timer_disable(&hw_timer);
  
  ret_code_t ret_code = nrfx_ppi_channel_disable(ppi_channel);
  APP_ERROR_CHECK(ret_code);
}

//------------------------------------------------------------------------------
static void stop(void)
{
  sampling_stop();
  //nrfx_saadc_uninit();
  nrf_saadc_channel_input_set(0, SAADC_CH_PSELP_PSELP_NC, SAADC_CH_PSELP_PSELP_NC);
  //nrf_saadc_int_disable(SAADC_INTENCLR_END_Clear << SAADC_INTENCLR_END_Pos);
  //nrf_saadc_event_clear(NRF_SAADC_EVENT_DONE);
  //nrf_saadc_event_clear(NRF_SAADC_EVENT_RESULTDONE);
  // nrf_saadc_event_clear(NRF_SAADC_EVENT_STOPPED);
  //NVIC_ClearPendingIRQ(SAADC_IRQn);
}

//------------------------------------------------------------------------------
static void event_handler(nrfx_saadc_evt_t const * p_event)
{
  ret_code_t err = 0;
  switch (p_event->type)
  {
    case NRFX_SAADC_EVT_DONE:
      NRF_LOG_DEBUG("Sample[0x%p]=%d. is_wiorking=%d",
                    p_event->data.done.p_buffer,
                    p_event->data.done.p_buffer[0],
                    is_working);
      if (is_working)
      {
        event_reporter(task, ADC_EVENT_SAMPLE, p_event->data.done.p_buffer[0]);
      }
      break;

    case NRFX_SAADC_EVT_BUF_REQ:
      if ((adc_task_config[task].samplerate) && (stop_flag == false))
      {
        err = nrfx_saadc_buffer_set(get_buffer(), BUFFER_SIZE);
        APP_ERROR_CHECK(err);
      }
      break;

    case NRFX_SAADC_EVT_CALIBRATEDONE:
      NRF_LOG_DEBUG("calibrate done");
      break;

    case NRFX_SAADC_EVT_READY:
      NRF_LOG_DEBUG("adc ready");
      event_reporter(task, ADC_EVENT_START, NULL);
      break;

    case NRFX_SAADC_EVT_FINISHED:
     NRF_LOG_DEBUG("adc finished");
      is_working = false;
      stop_flag = false;
      stop();
      nrf_mtx_unlock(&mutex);
      event_reporter(task, ADC_EVENT_STOP, NULL);
      break;

    default:
      NRF_LOG_DEBUG("SAADC evt %d", p_event->type);
      break;
  }
}

//-----------------------------------------------------------------------------
static void dummy_tmr_handler(nrf_timer_event_t event_type, void *p_context)
{
  NRF_LOG_DEBUG(__func__);
  __asm("nop");
}


//----------------------------------------------------------------------------
static void sampling_start(uint32_t samplerate)
{
  ASSERT(samplerate);
  uint32_t ticks = nrfx_timer_us_to_ticks(&hw_timer, (1000000/samplerate));
  NRF_LOG_DEBUG("Ticks %d", ticks);
  nrfx_timer_extended_compare(&hw_timer,
                              NRF_TIMER_CC_CHANNEL0,
                              ticks,
                              TIMER_SHORTS_COMPARE0_CLEAR_Msk,
                              false);

  ret_code_t ret_code = nrfx_ppi_channel_enable(ppi_channel);
  APP_ERROR_CHECK(ret_code);
  nrfx_timer_enable(&hw_timer);
}




//------------------------------------------------------------------------------
static void start(void)
{
  ret_code_t err_code = 0;
  nrfx_saadc_adv_config_t saadc_adv_config =
  {
    .oversampling = adc_task_config[task].oversample,
    .burst = adc_task_config[task].oversample != NRF_SAADC_OVERSAMPLE_DISABLED,
    .internal_timer_cc = 0,
    .start_on_end = true,
  };

  err_code = nrfx_saadc_offset_calibrate(NULL);
  APP_ERROR_CHECK(err_code);

  static nrfx_saadc_channel_t channel_config = {0};

  // Apply default config to each channel
  nrfx_saadc_channel_t config = NRFX_SAADC_DEFAULT_CHANNEL_SE(adc_task_config[task].pin, 0);
  config.channel_config.reference = adc_task_config[task].reference;
  config.channel_config.gain = adc_task_config[task].gain;
  config.channel_config.acq_time = adc_task_config[task].acq_time;
  config.channel_config.burst = adc_task_config[task].oversample != NRF_SAADC_OVERSAMPLE_DISABLED;
  // Copy to list of channel configs
  memcpy(&channel_config, &config, sizeof(config));
  uint8_t channel_mask = 1;


  err_code = nrfx_saadc_channels_config(&channel_config, 1);
  APP_ERROR_CHECK(err_code);

  err_code = nrfx_saadc_advanced_mode_set(channel_mask,
                                          adc_task_config[task].resolution,
                                          &saadc_adv_config,
                                          event_handler);
  APP_ERROR_CHECK(err_code);

  // Configure two buffers to ensure double buffering of samples, to avoid data loss when the sampling frequency is high
  err_code = nrfx_saadc_buffer_set(&buffer[0][0], BUFFER_SIZE);
  APP_ERROR_CHECK(err_code);
  is_working = true;
  if (adc_task_config[task].samplerate)
  {
    err_code = nrfx_saadc_buffer_set(&buffer[1][0], BUFFER_SIZE);
    APP_ERROR_CHECK(err_code);
    err_code = nrfx_saadc_mode_trigger();
    APP_ERROR_CHECK(err_code);
    sampling_start(adc_task_config[task].samplerate);
  }
  else
  {
    err_code = nrfx_saadc_mode_trigger();
    APP_ERROR_CHECK(err_code);
    nrf_saadc_task_trigger(NRF_SAADC_TASK_SAMPLE);
  }
}



//------------------------------------------------------------------------------
//    Extern functionss
//------------------------------------------------------------------------------
void ADC_Startup(void)
{
  nrf_mtx_init(&mutex);
  const nrfx_timer_config_t timer_config =
  {
    .frequency          = NRF_TIMER_FREQ_1MHz,
    .mode               = NRF_TIMER_MODE_TIMER,
    .bit_width          = NRF_TIMER_BIT_WIDTH_32,
    .interrupt_priority = APP_IRQ_PRIORITY_LOWEST,
    .p_context          = NULL,
  };
  ret_code_t err_code = nrfx_timer_init(&hw_timer, &timer_config, dummy_tmr_handler);
  APP_ERROR_CHECK(err_code);

  err_code = nrfx_ppi_channel_alloc(&ppi_channel);
  APP_ERROR_CHECK(err_code);

  err_code = nrfx_ppi_channel_assign(ppi_channel,
                                    nrfx_timer_event_address_get(&hw_timer, NRF_TIMER_EVENT_COMPARE0),
                                    nrf_saadc_task_address_get(NRF_SAADC_TASK_SAMPLE));
  APP_ERROR_CHECK(err_code);

  err_code = nrfx_saadc_init(NRFX_SAADC_CONFIG_IRQ_PRIORITY);
  APP_ERROR_CHECK(err_code);
}


//------------------------------------------------------------------------------
bool ADC_Start(adc_task_t adc_task)
{
  bool retval = false;
  ASSERT(adc_task < ADC_TOTAL_TASKS);
  if (nrf_mtx_trylock(&mutex))
  {
    task = adc_task;
    start();
    retval = true;
  }
  NRF_LOG_INFO("%s %s %s",__func__, adc_task_str[adc_task], retval? "Ok":"Busy");
  return retval;
}

//------------------------------------------------------------------------------
void ADC_Stop(void)
{
  NRF_LOG_INFO(__func__);
  stop_flag = true;
  is_working = false;
}


