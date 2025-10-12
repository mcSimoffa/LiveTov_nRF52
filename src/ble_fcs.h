/*!  \file ble_fcs.h
 *
 * \brief Flexible custom service
 *
 * \detail For creating a service with fully adjusted charackteristic set.
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* SDK headers */
#include "sdk_errors.h"

/* System headers */
#include "ble_srv_common.h"
#include "nrf_section_iter.h"
#include "nrf_mtx.h"
#include "nrf_ble_gatt.h"

#define BLE_FCS_HANDLER_PRIORITY_COUNT    5


#define READ_PERMITTION               0x01
#define WRITE_PERMITTION              0x02
#define NOTIFY_PERMITTION             0x04
#define DEFFERED_READ                 0x10
#define DEFFERED_WRITE                0x20


typedef struct
{
  uint16_t        uuid;
  uint8_t         size_min;
  uint16_t        size_max;
  uint8_t         permittion;
  security_req_t  read_access;
  security_req_t  write_access;
  security_req_t  cccd_write_access;
  uint8_t         *p_read_init_value;
} ble_fcs_char_config_t;


typedef enum
{
  BLE_FCS_EVENT_CCCD_CHANGED,
  BLE_FCS_EVENT_WRITE,
  BLE_FCS_EVENT_WRITE_REQUEST,
  BLE_FCS_EVENT_READ_REQUEST,
  BLE_FCS_EVENT_HVX_COMPLETED,
  BLE_FCS_EVENT_MAX,
} ble_fcs_evt_type_t;

#define EVENT_STR() {\
  "CCCD_CHANGED", \
  "WRITE",        \
  "WRITE_REQUEST",\
  "READ_REQUEST", \
  "HVX_COMPLETED",}


typedef struct
{
  ble_fcs_evt_type_t  type;
  uint8_t             channel;
  union
  {
    struct
    {
      bool enabled;
    } cccd_changed;

    struct
    {
      const uint8_t *p_data;
      size_t   size;
    } rd_wr;
  } op;
} ble_fcs_evt_t;


/*! \brief Structure that holds come info about a characteristic.
*/
typedef struct
{
  uint16_t uuid;                    //< Characteristic UUID.
  ble_gatts_char_handles_t handles; //< Characteristic handles.
} characteristic_t;


typedef struct
{
  const ble_uuid128_t   *base_uuid;
  uint16_t              service_uuid;
  uint16_t              conn_handle;
  ble_fcs_char_config_t *char_config;
  characteristic_t      *chars;
  uint32_t              chars_amount;
  nrf_mtx_t             write_protect_mtx;
  bool                  hvx_busy;
  bool                  started;
  uint8_t               pending_authorize_request_type;
} ble_fcs_t;



/*! \brief   Macro for defining a ble_fcs instance.
 *
 * \param   _name       Name of the instance.
 * \param  _p_char      Pointer to charackteristic configuration array
 * \param  char_amount Amount of charackteristics
 * \hideinitializer
 */
#define BLE_FCS_DEF(_name, _p_base_uuid, _serv_uuid, _p_char, _amount)              \
STATIC_ASSERT(_amount > 0, "At least one charackteristic should be");               \
static ble_fcs_t _name =                                                            \
{                                                                                   \
  .base_uuid = (const ble_uuid128_t*)&(ble_uuid128_t)_p_base_uuid,                   \
  .service_uuid = _serv_uuid,                                                       \
  .chars = (characteristic_t*)&(characteristic_t[_amount]){},                       \
  .char_config = _p_char,                                                           \
  .chars_amount = _amount,                                                          \
}                                                                                   \


typedef void (*ble_fcs_evt_handler_t)(ble_fcs_t *p_ble_fcs, ble_fcs_evt_t * p_evt);

/*! \brief   Macro for registering an event handler for FCS service events.
            Modules that want to get events from this module
            must register the handler using this macro.
 *
 * \details This macro places the handler in a section named "fcs_events".
 *
 * \param[in]   _prio   Priority of the given handler.
 * \param[in]   _handler    Event handler (\ref ble_fcs_evt_handler_t).
 */
#define BLE_FCS_HANDLER_REGISTER(_prio, _handler)                                       \
  STATIC_ASSERT(_prio < BLE_FCS_HANDLER_PRIORITY_COUNT, "Priority level unavailable."); \
  NRF_SECTION_SET_ITEM_REGISTER(fcs_events, _prio,                                      \
  static ble_fcs_evt_handler_t const CONCAT_2(_handler, _handler_function)) = (_handler)


/*!
 * \brief Initialize the FCS Service.

 * \param[in] p_ble_fcs - instance of FCS service created by \ref BLE_FCS_DEF
*/
void ble_fcs_init(ble_fcs_t *p_ble_fcs);


/*! \brief Function for handling BLE events.
 *  This function shouls be invoke from top level app
 * \param[in]   p_ble_evt   Bluetooth stack event.
 * \param[in]   p_context   should contain ble_fcs_t object pointer
 */
void ble_fcs_on_ble_evt(ble_evt_t const * p_ble_evt, void * p_context);

/*! \brief Function for handling BLE GATT events.
 *  This function shouls be invoke from top level app
 * \param[in]   p_gatt      GATT instance.
 * \param[in]   p_evt       GATT event.
 * \param[in]   p_context   should contain ble_fcs_t object pointer
 */
void ble_fcs_on_gatt_evt(nrf_ble_gatt_t * p_gatt,
                        nrf_ble_gatt_evt_t const * p_evt,
                        void * p_context);

/*!
 * \brief Notify data
 *
 * Send data over notification packets.

 * \param[in] p_ble_fcs - instance of FCS service created by \ref BLE_FCS_DEF
 * \param[in] channel Over which data channel will data be sent.
 * \param[in] data    Pointer to the data buffer.
 * \param[in] data_len  Data length to send in bytes. To determine the maximum value use
 *                      ble_fcs_max_payload_get function. Should be more than 0.
 *
 * \retval True, if the notification packet was sent.
 * \retval False    1. If the Softdevice is busy processing previous notifications. Caller
 *                    should wait for BLE_FCS_EVT_DATA_SEND_COMPLETE event and try again.
 *                  2. If given data_len was 0.
 */
bool ble_fcs_channel_data_notify(ble_fcs_t *p_ble_fcs,
                                uint32_t ch,
                                uint8_t *data,
                                uint16_t len);

/*!
 * \brief Set data for Client read
 *
 * Just put the data to internal read buffer.

 * \param[in] p_ble_fcs - instance of FCS service created by \ref BLE_FCS_DEF
 * \param[in] channel Data channel for that operation.
 * \param[in] data    Pointer to the data buffer.
 * \param[in] data_len  Data length to send in bytes. To determine the maximum value use
 *                      ble_fcs_max_payload_get function. Should be more than 0.
 *
 * \retval True, if data accepted.
 * \retval False if data rejected
 */
ret_code_t ble_fcs_channel_data_set(ble_fcs_t *p_ble_fcs,
                                uint32_t ch,
                                uint8_t *data,
                                uint16_t len);


bool ble_fcs_read_reply(ble_fcs_t *p_ble_fcs,
                        uint32_t ch,
                        uint16_t status,
                        uint8_t *data,
                        uint16_t len);


/*!
 * \brief Check whether the BLE stack is busy processing notification packets.
 *
  * \param[in] p_ble_fcs - instance of FCS service created by \ref BLE_FCS_DEF
 * \retval True   BLE stack is busy.
 * \retval False  BLE stack is not busy.
 */
bool ble_fcs_is_tx_busy(ble_fcs_t *p_ble_fcs);

const char *ble_fcs_event_stringify(ble_fcs_evt_type_t event);


#ifdef __cplusplus
}
#endif
