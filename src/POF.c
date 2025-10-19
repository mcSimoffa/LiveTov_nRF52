/* INCLUDES ******************************************************************/
#include <ctype.h>
#include "sdk_common.h"
#include "nrf_sdm.h"
#include "nrf_sdh.h"
#include "nrf_sdh_soc.h"
#include "nrfx_power.h"
#include "nrf_assert.h"

#include "POF.h"

/* DEFINITIONS ***************************************************************/


// EMPTY < 2.0 < LOW < 2.2 < MID < 2.8 < FULL
#define POF_TRESH_MID     NRF_POWER_POFTHR_V28
#define POF_TRESH_LOW     NRF_POWER_POFTHR_V22
#define POF_TRESH_EMP     NRF_POWER_POFTHR_V20
#define POF_TRESH_PSEUDO  NRF_POWER_POFTHR_V17   // pseudo level to use in EMPTyt state

#define NRF_LOG_MODULE_NAME     POF
#define NRF_LOG_LEVEL           3
#include "nrf_log.h"
NRF_LOG_MODULE_REGISTER();

//----------------------------------------------------------------------
//      PRIVATE TYPES
//----------------------------------------------------------------------
typedef struct
{
  uint8_t         index;
  bool            onPofEvt;
  bool            pending;
} pof_ctx_t;

typedef struct
{
  uint8_t   thr;
  bat_lvl_t bat_level;
  char      *level_name;
} level_descr_t;


static void pof_nrfx_handler(void);

//----------------------------------------------------------------------
//      PRIVATE VARIABLES
//----------------------------------------------------------------------

static pof_ctx_t pof_ctx;

static const level_descr_t  level_descr[] =
{
  {
    .thr = NRF_POWER_POFTHR_V28, .bat_level = BAT_LVL_2V8, .level_name = "POF2V8",
  },
  {
    .thr = NRF_POWER_POFTHR_V27, .bat_level = BAT_LVL_2V7, .level_name = "POF2V7",
  },
  {
    .thr = NRF_POWER_POFTHR_V26, .bat_level = BAT_LVL_2V6, .level_name = "POF2V6",
  },
  {
    .thr = NRF_POWER_POFTHR_V25, .bat_level = BAT_LVL_2V5, .level_name = "POF2V5",
  },
   {
    .thr = NRF_POWER_POFTHR_V24, .bat_level = BAT_LVL_2V4, .level_name = "POF2V4",
  },
   {
    .thr = NRF_POWER_POFTHR_V23, .bat_level = BAT_LVL_2V3, .level_name = "POF2V3",
  },
   {
    .thr = NRF_POWER_POFTHR_V22, .bat_level = BAT_LVL_2V2, .level_name = "POF2V2",
  },
};


static nrfx_power_pofwarn_config_t pof_config=
{
  .handler = pof_nrfx_handler,
};

// Create section "pof_data".
NRF_SECTION_SET_DEF(pof_data, pof_cb_t, POF_HANDLER_PRIORITY_COUNT);

//----------------------------------------------------------------------
//      PRIVATE FUNCTIONS
//----------------------------------------------------------------------
static void pof_sys_evt_handler(uint32_t sys_evt, void * p_context)
{
  (void)(p_context);
  if (sys_evt == NRF_EVT_POWER_FAILURE_WARNING)
  {
    pof_ctx.onPofEvt = true;
  }
}
NRF_SDH_SOC_OBSERVER(m_pof_obs, 0, pof_sys_evt_handler, NULL);


//-----------------------------------------------------------------------------
static void pof_nrfx_handler(void)
{
  pof_ctx.onPofEvt = true;
}


//-----------------------------------------------------------------------------
static void set_threshold(nrf_power_pof_thr_t thresh)
{
#ifndef DISABLE_SD
  if (nrf_sdh_is_enabled())
  {
    uint32_t err;
    sd_power_pof_enable(false);
    err = sd_power_pof_threshold_set(thresh);
    if (err != NRF_SUCCESS)
    {
      ASSERT(false);
    }
    sd_power_pof_enable(true);
    pof_ctx.pending = false;
    NRF_LOG_INFO("%s: Set thr %d", __func__, level_descr[pof_ctx.index].thr);
  }
  else
  {
    pof_ctx.pending = true;
    NRF_LOG_INFO("%s: Thr setting pending");
  }
#else
  pof_config.thr = thresh;
  nrfx_power_pof_disable();
  nrfx_power_pof_enable(&pof_config);
#endif
}


//----------------------------------------------------------------------
static void event_report(void)
{
  nrf_section_iter_t   handlers_iter;    // POF handlers iterator.
  nrf_section_iter_init(&handlers_iter, &pof_data);
   // Executing all callbacks.
    for (; nrf_section_iter_get(&handlers_iter) != NULL;
          nrf_section_iter_next(&handlers_iter))
  {
    pof_cb_t *p_handler = (pof_cb_t*) nrf_section_iter_get(&handlers_iter);
      NRF_LOG_DEBUG("%s: Handler 0x%p invoking", __func__, (uint32_t)*p_handler);
       (*p_handler)();
  }
}

//----------------------------------------------------------------------
//      PRIVATE FUNCTIONS
//----------------------------------------------------------------------
void POF_Init(void)
{
  pof_ctx.index = 0;
  NRF_LOG_INFO("POF reset");
  pof_ctx.onPofEvt = false;

#ifdef DISABLE_SD
  nrfx_power_config_t pwr_config =
  {
    .dcdcen = true,
  };
  nrfx_power_init(&pwr_config);
  nrfx_power_pof_init(&pof_config);
#endif
}

//----------------------------------------------------------------------
void POF_Start(void)
{
  set_threshold(level_descr[pof_ctx.index].thr);
}

//----------------------------------------------------------------------
void POF_Process(void)
{
  if (pof_ctx.onPofEvt)
  {
    pof_ctx.onPofEvt = false;

    if (pof_ctx.index < ARRAY_SIZE(level_descr) - 1)
    {
      pof_ctx.index++;
      set_threshold(level_descr[pof_ctx.index].thr);
      NRF_LOG_INFO("BAT LVL %s", level_descr[pof_ctx.index].level_name);
      event_report();
    }
  }

  if (pof_ctx.pending)
  {
    set_threshold(level_descr[pof_ctx.index].thr);
  }
}


//----------------------------------------------------------------------
bat_lvl_t POF_GetBatteryLevel(void)
{
  return level_descr[pof_ctx.index].bat_level;
}

//----------------------------------------------------------------------
#ifdef POF_TEST
bool POF_EmulateLevel(bat_lvl_t lvl)
{

  bool retval = false;
  bat_lvl_t old_index = pof_ctx.index;
  uint8_t i = 0;

  // find requested level in table
  for (i=0; i<UTL_ARRAY_SIZE(level_descr); i++)
  {
    if (level_descr[i].bat_level == lvl)
    {
      pof_ctx.index = i;
      break;
    }
  }

  if (i < UTL_ARRAY_SIZE(level_descr))
  {
    retval = true;
    NRF_LOG_INFO("Emulate bat level %s -> %s", level_descr[old_index].level_name, level_descr[pof_ctx.index].level_name);
    CRITICAL_REGION_ENTER();
    if (old_index != pof_ctx.index)
    {
      set_threshold(level_descr[pof_ctx.index].thr);
    }
    CRITICAL_REGION_EXIT();
  }
  else
  {
     NRF_LOG_INFO("Wrong level %d", lvl);
  }

  return retval;
}
#endif



