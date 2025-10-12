#include "sdk_common.h"

#ifndef ADC_EMULATION

#include "nrf_error.h"
#include "app_timer.h"
#include "nrf_assert.h"

#include "I2C.h"


//-----------------------------------------------------------------------------
//  DEFINITIONS
//-----------------------------------------------------------------------------
#define NRF_LOG_MODULE_NAME     I2C
#define NRF_LOG_LEVEL           3
#include "nrf_log.h"
NRF_LOG_MODULE_REGISTER();


//------------------------------------------------------------------------------
//    PRIVATE functions
//------------------------------------------------------------------------------
static void tmrEvt(void* context)
{
  i2c_inst_t *inst = (i2c_inst_t *)context;
  if (inst->context->state > I2C_IDLE)
  {
    NRF_LOG_WARNING("I2C[%p] timeout", inst);
    inst->context->state = I2C_BUS_ERROR;
    inst->event_cb(I2C_ERROR_TIMEOUT, &inst->context->xfer);
  }
}


//------------------------------------------------------------------------------
static void I2cEventHandlerIrq(nrfx_twim_evt_t const* event, void* context)
{
  APP_ERROR_CHECK_BOOL(event != NULL);
  i2c_inst_t *inst = (i2c_inst_t *)context;

  static const char *strErrs[] =
  {
    "DONE",
    "ADDR_NACK",
    "DATA_NACK",
    "OVERRUN",
    "BUS_ERR",
  };

  inst->context->tmr_pending_req = I2C_TIMER_STOP_REQ;

  if (inst->context->state != I2C_BUS_ERROR)
  {
    if (event->type == NRFX_TWIM_EVT_DONE)
    {
      inst->context->state = I2C_READY;
    }
    else
    {
      NRF_LOG_WARNING("I2C[%p] err %s", inst, strErrs[event->type]);
      inst->context->state = I2C_BUS_ERROR;
    }

    inst->event_cb(event->type, &event->xfer_desc);
  }
}

//------------------------------------------------------------------------------
//    PUBLIC functions
//------------------------------------------------------------------------------
void I2C_Startup(const i2c_inst_t *inst, nrfx_twim_config_t config)
{
  ret_code_t err = app_timer_create(&inst->tmr, APP_TIMER_MODE_SINGLE_SHOT, tmrEvt);
  APP_ERROR_CHECK(err);
  memcpy(&inst->context->config, &config, sizeof(nrfx_twim_config_t));
}

//------------------------------------------------------------------------------
void I2C_Process(const i2c_inst_t *inst)
{
  if (inst->context->tmr_pending_req == I2C_TIMER_STOP_REQ)
  {
    inst->context->tmr_pending_req = I2C_TIMER_NO_REQ;
    ret_code_t ret_code = app_timer_stop(inst->tmr);
    APP_ERROR_CHECK(ret_code);
  }
  else if (inst->context->tmr_pending_req == I2C_TIMER_START_REQ)
  {
    inst->context->tmr_pending_req = I2C_TIMER_NO_REQ;
    ret_code_t ret_code = app_timer_start(inst->tmr, inst->timeout, (void*)inst);
    APP_ERROR_CHECK(ret_code);
  }
}

//------------------------------------------------------------------------------
ret_code_t I2C_PowerOn(const i2c_inst_t *inst, uint8_t addr)
{
  if (inst->context->state == I2C_IDLE)
  {
    NRF_LOG_INFO("Enable I2C[%p]", inst);
    inst->context->state = I2C_READY;
    inst->context->xfer.address = addr;
    nrfx_err_t err_code = nrfx_twim_init(&inst->inst, &inst->context->config, I2cEventHandlerIrq, (void*)inst);
    APP_ERROR_CHECK(err_code);
    nrfx_twim_enable(&inst->inst);
    return NRF_SUCCESS;
  }
  return NRF_ERROR_INVALID_STATE;
}

//------------------------------------------------------------------------------
ret_code_t I2C_PowerOff(const i2c_inst_t *inst)
{
  if (inst->context->state != I2C_IDLE)
  {
    NRF_LOG_INFO("Disable I2C[%p]", inst);
    inst->context->tmr_pending_req = I2C_TIMER_STOP_REQ;
    nrfx_twim_disable(&inst->inst);
    nrfx_twim_uninit(&inst->inst);
    inst->context->state = I2C_IDLE;
    return NRF_SUCCESS;
  }
  return NRF_ERROR_INVALID_STATE;
}

//------------------------------------------------------------------------------
ret_code_t I2C_Transfer(const i2c_inst_t *inst, uint8_t *p_tx, uint8_t tx_len, uint8_t *p_rx, uint8_t rx_len)
{
  APP_ERROR_CHECK_BOOL(tx_len <= inst->max_tx_len);
  APP_ERROR_CHECK_BOOL(rx_len <= inst->max_rx_len);

  if (inst->context->state == I2C_BUS_ERROR)
  {
    return NRF_ERROR_INTERNAL;
  }

  if (inst->context->state != I2C_READY)
  {
    return NRF_ERROR_BUSY;
  }

  if (tx_len && rx_len)
  {
    APP_ERROR_CHECK_BOOL(p_rx != NULL);
    APP_ERROR_CHECK_BOOL(p_tx != NULL);
    inst->context->xfer.p_primary_buf = p_tx;
    inst->context->xfer.primary_length = tx_len;
    inst->context->xfer.p_secondary_buf = p_rx;
    inst->context->xfer.secondary_length = rx_len;
    inst->context->xfer.type = NRFX_TWIM_XFER_TXRX;
  }
  else if (tx_len && (rx_len == 0))
  {
   APP_ERROR_CHECK_BOOL(p_tx != NULL);
    inst->context->xfer.p_primary_buf = p_tx;
    inst->context->xfer.primary_length = tx_len;
    inst->context->xfer.p_secondary_buf = NULL;
    inst->context->xfer.secondary_length = 0;
    inst->context->xfer.type = NRFX_TWIM_XFER_TX;
  }
  else if ((tx_len == 0) && rx_len)
  {
    APP_ERROR_CHECK_BOOL(p_rx != NULL);
    inst->context->xfer.p_primary_buf = p_rx;
    inst->context->xfer.primary_length = rx_len;
    inst->context->xfer.p_secondary_buf = NULL;
    inst->context->xfer.secondary_length = 0;
    inst->context->xfer.type = NRFX_TWIM_XFER_RX;
  }
  else
  {
    APP_ERROR_CHECK_BOOL(false);
  }

  nrfx_err_t errorCode = nrfx_twim_xfer(&inst->inst, &inst->context->xfer, 0);
  APP_ERROR_CHECK(errorCode);

  inst->context->tmr_pending_req = I2C_TIMER_START_REQ;

  return NRF_SUCCESS;
}

#endif