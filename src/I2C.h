/*!
 * \brief I2C Driver
 * \copyright Copyright (c) 2023 ABCloudz
 * \details I2C driver implementation based on standard nrfx_twim driver but with timeout
 */

#ifndef I2C_H
#define I2C_H

#include <stdint.h>
#include <stdbool.h>
#include "nrfx_twim.h"
#include "app_timer.h"

#ifdef __cplusplus
extern "C" {
#endif

/*!
 * \brief I2C internal state
 */
typedef enum
{
  I2C_IDLE,
  I2C_READY,
  I2C_TRANSFER,
  I2C_BUS_ERROR,
} i2c_transf_state_t;

/*!
 * \brief I2C event type
 * \details based on nrfx_twim_evt_type_t but with additional state
 */
typedef enum
{
  I2C_SUCCESS       = NRFX_TWIM_EVT_DONE,
  I2C_ERR_ADDR_NACK = NRFX_TWIM_EVT_ADDRESS_NACK,
  I2C_ERR_DATA_NACK = NRFX_TWIM_EVT_DATA_NACK,
  I2C_ERR_OVRRUN    =  NRFX_TWIM_EVT_OVERRUN,
  I2C_ERR_BUS       =  NRFX_TWIM_EVT_BUS_ERROR,
  I2C_ERROR_TIMEOUT,
} i2c_err_type_t;

/*!
 * \brief I2C timer pending operation type
 * \details all app_timer operation are performed in main context
            for preventing interrupt priority conflicts in fast I2C communication
 */
typedef enum
{
  I2C_TIMER_NO_REQ,
  I2C_TIMER_START_REQ,
  I2C_TIMER_STOP_REQ,
} i2c_timer_req_t;


/*!
 * \brief I2C internal context
 */
typedef struct
{
  i2c_transf_state_t    state;
  nrfx_twim_xfer_desc_t xfer;
  nrfx_twim_config_t    config;
  i2c_timer_req_t       tmr_pending_req;
} i2c_ctx_t;

/*!
 * \brief Callback function to handle I2C events
 */
typedef void (*i2c_event_cb_t)(i2c_err_type_t ev_type, const nrfx_twim_xfer_desc_t *evtDesc);

/*!
 * \brief I2C public instance
 */
typedef struct
{
  const nrfx_twim_t  inst;
  uint8_t           *txBuf;
  uint8_t           *rxBuf;
  uint32_t          timeout;
  i2c_event_cb_t    event_cb;
  uint8_t           max_tx_len;
  uint8_t           max_rx_len;
  app_timer_id_t    tmr;
  i2c_ctx_t         *context;
} i2c_inst_t;


/*!
 * \brief I2C instance definition
 * \param _name - instance name
 * \param _inst_num - TWI instance num
 * \param _tx_len - the length of tx buffer
 * \param _rx_len - the length of rx buffer
 * \param _to - communication timeout in ticks
 * \param _ev_cb - callback for commununication done event handling
 * \param _err_cb - callback for all communication errors handling
 */
#define I2C_INST_DEF(_name, _inst_num, _tx_len, _rx_len, _to, _ev_cb)   \
APP_TIMER_DEF(_name ## _tmr);                                           \
static const i2c_inst_t  _name =                                        \
{                                                                       \
  .inst = NRFX_TWIM_INSTANCE(_inst_num),                                \
  .txBuf = (uint8_t*)&(uint8_t[(_tx_len)]){0},                          \
  .rxBuf = (uint8_t*)&(uint8_t[(_rx_len)]){0},                          \
  .timeout = (_to),                                                     \
  .event_cb = _ev_cb,                                                   \
  .max_tx_len = (_tx_len),                                              \
  .max_rx_len = (_rx_len),                                              \
  .tmr = _name ## _tmr,                                                 \
  .context = (i2c_ctx_t*)&(i2c_ctx_t){0},                               \
}

//------------------------------------------------------------------------------
// Function prototypes
//------------------------------------------------------------------------------
/*! \brief I2C driver startup
    \param inst - pointer to inctance I2C_INST_DEF created
    \param config - TWI master configuration
*/
void I2C_Startup(const i2c_inst_t *inst, nrfx_twim_config_t config);

/*! \brief I2C driver process function
    \param inst - pointer to inctance I2C_INST_DEF created
*/
void I2C_Process(const i2c_inst_t *inst);


/*! \brief I2C driver power on
    \param inst - pointer to inctance I2C_INST_DEF created
    \param addr I2C address
*/
ret_code_t I2C_PowerOn(const i2c_inst_t *inst, uint8_t addr);


/*! \brief I2C driver power off
    \param inst - pointer to inctance I2C_INST_DEF created
*/
ret_code_t I2C_PowerOff(const i2c_inst_t *inst);


/*! \brief I2C driver transfer
    \param inst - pointer to inctance I2C_INST_DEF created
    \param p_tx - pointer to data for transmitt or NULL
    \param tx_len - transmitt data length or zero
    \param p_rx - pointer to destination for the read data storing or NULL
    \param rx_len - received data length or zero

    \return nrfx_twim_xfer() retcode is propogated
*/
ret_code_t I2C_Transfer(const i2c_inst_t *inst, uint8_t *p_tx, uint8_t tx_len, uint8_t *p_rx, uint8_t rx_len);

#ifdef __cplusplus
}
#endif

#endif // I2C_H
