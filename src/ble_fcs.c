#include "nrf_assert.h"
#include "sdk_common.h"
#include "nordic_common.h"
#include "app_error.h"
#include "nrf_sdh_ble.h"
#include "ble_conn_state.h"

#include "ble_fcs.h"

#define NRF_LOG_MODULE_NAME   ble_fcs
#define NRF_LOG_LEVEL         3
#include "nrf_log.h"
NRF_LOG_MODULE_REGISTER();


/*! ---------------------------------------------------------------------------
          DEFINES
  --------------------------------------------------------------------------- */
#if NRF_SDH_DISPATCH_MODEL != 0
#warning "Only INTERRUPT dispatch model supporting extremally throughput"
#endif

#define INVALID_CHANNEL     UINT32_MAX


/*! ---------------------------------------------------------------------------
          PRIVATE TYPES
  --------------------------------------------------------------------------- */
typedef struct
{
  uint32_t idx;
  bool is_cccd;
} handle_to_idx_result_t;


/*! ---------------------------------------------------------------------------
          LOCAL VARIABLES
  --------------------------------------------------------------------------- */
// Create section "fcs_events".
NRF_SECTION_SET_DEF(fcs_events, ble_fcs_evt_handler_t, BLE_FCS_HANDLER_PRIORITY_COUNT);
static char * event_str[] = EVENT_STR();

#ifndef DISABLE_SD
/*! ---------------------------------------------------------------------------
         LOCAL FUNCTIONS
  --------------------------------------------------------------------------- */
static handle_to_idx_result_t handle_to_char_idx(ble_fcs_t *inst, uint16_t handle)
 {
  handle_to_idx_result_t result = {INVALID_CHANNEL, false};
  for (uint32_t channel = 0; channel < inst->chars_amount; channel++)
  {
    if (handle == inst->chars[channel].handles.cccd_handle)
    {
      result.idx = channel;
      result.is_cccd = true;
      break;
    }
    else if (handle == inst->chars[channel].handles.value_handle)
    {
      result.idx = channel;
      result.is_cccd = false;
      break;
    }
  }
  return result;
}


//------------------------------------------------------------------------------
static void event_reporter(ble_fcs_t *p_ble_fcs, ble_fcs_evt_t *p_evt)
{
  nrf_section_iter_t   handlers_iter;
  nrf_section_iter_init(&handlers_iter, &fcs_events);
 // Executing all callbacks.
  for (; nrf_section_iter_get(&handlers_iter) != NULL;
        nrf_section_iter_next(&handlers_iter))
  {
    ble_fcs_evt_handler_t *handler = (ble_fcs_evt_handler_t*) nrf_section_iter_get(&handlers_iter);
    NRF_LOG_DEBUG("%s: Handler 0x%p invoking", __func__, (uint32_t)(*handler));
    (*handler)(p_ble_fcs, p_evt);
  }
}



//------------------------------------------------------------------------------
static void on_att_mtu_update(ble_fcs_t *p_ble_fcs, nrf_ble_gatt_evt_t const *evt)
{
  NRF_LOG_INFO("%s new att mtu %d", __func__, evt->params.att_mtu_effective);
}



/*! \brief Function for handling the Connect event.
 *
 * \param[in] p_ble_fcs - instance of FCS service created by \ref BLE_FCS_DEF
 * \param[in] ble_evt  Event received from the BLE stack.
 */
static void on_connected(ble_fcs_t *p_ble_fcs, ble_evt_t const *ble_evt)
{
  p_ble_fcs->conn_handle = ble_evt->evt.gap_evt.conn_handle;

  // update read values without deffered read feature if necessary
  for (uint32_t i=0; i<p_ble_fcs->chars_amount; i++)
  {
    if (p_ble_fcs->chars[i].fupd)
    {
      ASSERT((p_ble_fcs->char_config[i].read_access & READ_PERMITTION)
      && ((p_ble_fcs->char_config[i].read_access & DEFFERED_READ) == 0));

      ret_code_t err = ble_fcs_channel_data_set(p_ble_fcs, i,
                                  p_ble_fcs->char_config[i].p_read_init_value,
                                  p_ble_fcs->chars[i].fupd);
      APP_ERROR_CHECK(err);
      NRF_LOG_INFO("Read value for char %d was updated (%db)", i, p_ble_fcs->chars[i].fupd);
      p_ble_fcs->chars[i].fupd = 0;
    }
  }
}


/*! \brief Function for handling the Disconnect event.
 *
 * \param[in] p_ble_fcs - instance of FCS service created by \ref BLE_FCS_DEF
 * \param[in] ble_evt Event received from the BLE stack.
 */
static void on_disconnected(ble_fcs_t *p_ble_fcs, ble_evt_t const *ble_evt)
{
  p_ble_fcs->conn_handle = BLE_CONN_HANDLE_INVALID;
}

/*!  \brief Prepares and sends an authorized reply for a given authorized request.
 *
 * \param[in] write_evt        Event type that requires a authorized reply.
 */
static void write_reply(uint16_t conn_handle, const ble_gatts_evt_write_t *write_evt)
{
  ASSERT(write_evt);
  const ble_gatts_rw_authorize_reply_params_t auth_reply =
  {
    .type = BLE_GATTS_AUTHORIZE_TYPE_WRITE,
    .params =
     {
      .write.p_data = write_evt->data,
      .write.len = write_evt->len,
      .write.offset = write_evt->offset,
      .write.update = 1,
      .write.gatt_status = BLE_GATT_STATUS_SUCCESS,
      },
  };
  ret_code_t ret_code = sd_ble_gatts_rw_authorize_reply(conn_handle, &auth_reply);
  APP_ERROR_CHECK(ret_code);
}


/*!
 * \brief Function for handling the auth replay event
 *
 * \param[in] p_ble_fcs - instance of FCS service created by \ref BLE_FCS_DEF
 * \param[in] ble_evt     Event received from the BLE stack.
 */
static void on_authorize_request(ble_fcs_t *p_ble_fcs, ble_evt_t const *ble_evt)
{
  ble_fcs_evt_t event = {};

  if (ble_evt->evt.gatts_evt.params.authorize_request.type == BLE_GATTS_AUTHORIZE_TYPE_READ)
  {
    const ble_gatts_evt_read_t *p_read_evt = &ble_evt->evt.gatts_evt.params.authorize_request.request.read;
    handle_to_idx_result_t channel_cccd_pair = handle_to_char_idx(p_ble_fcs, p_read_evt->handle);
    if ((channel_cccd_pair.is_cccd == false) && (channel_cccd_pair.idx != INVALID_CHANNEL))
    {
      event.type = BLE_FCS_EVENT_READ_REQUEST;
      event.channel = channel_cccd_pair.idx;
      event_reporter(p_ble_fcs, &event);
    }
    else
    {
      NRF_LOG_WARNING("GATT Read Request did not match to any known handle");
    }
  }
  else if (ble_evt->evt.gatts_evt.params.authorize_request.type == BLE_GATTS_AUTHORIZE_TYPE_WRITE)
  {
    const ble_gatts_evt_write_t *p_write_evt = &ble_evt->evt.gatts_evt.params.authorize_request.request.write;
    handle_to_idx_result_t channel_cccd_pair = handle_to_char_idx(p_ble_fcs, p_write_evt->handle);
    if ((channel_cccd_pair.is_cccd == false) && (channel_cccd_pair.idx != INVALID_CHANNEL))
    {
      event.type = BLE_FCS_EVENT_WRITE_REQUEST;
      event.op.rd_wr.size = p_write_evt->len;
      event.op.rd_wr.p_data = p_write_evt->data;
      event.channel = channel_cccd_pair.idx;
      event_reporter(p_ble_fcs, &event);
      write_reply(p_ble_fcs->conn_handle, p_write_evt);
    }
    else
    {
      NRF_LOG_WARNING("GATT Write Request did not match to any known handle");
    }
  }
}



/*!
 * \brief Function for handling the write event
 *
 * \param[in] p_ble_fcs - instance of FCS service created by \ref BLE_FCS_DEF
 * \param[in] ble_evt   Event received from the BLE stack.
 */
static void on_write(ble_fcs_t *p_ble_fcs, ble_evt_t const *ble_evt)
{
  ble_gatts_evt_write_t const *write_evt = &ble_evt->evt.gatts_evt.params.write;

  handle_to_idx_result_t idx_cccd_pair = handle_to_char_idx(p_ble_fcs, write_evt->handle);
  if (idx_cccd_pair.idx == INVALID_CHANNEL)
  {
    return;
  }

  if (idx_cccd_pair.is_cccd && (write_evt->len == 2))
  {
    ble_fcs_evt_t event =
    {
      .type = BLE_FCS_EVENT_CCCD_CHANGED,
      .channel = idx_cccd_pair.idx,
      .op.cccd_changed = ble_srv_is_notification_enabled(write_evt->data),
    };
    event_reporter(p_ble_fcs, &event);
  }
  else if (idx_cccd_pair.is_cccd == false)
  {
    ble_fcs_evt_t event =
    {
      .type = BLE_FCS_EVENT_WRITE,
      .channel = idx_cccd_pair.idx,
      .op.rd_wr =
      {
        .p_data = write_evt->data,
        .size = write_evt->len,
      },
    };
    event_reporter(p_ble_fcs, &event);
  }
}


/*! \brief Function for handling the TX_COMPLETE event.
*/
static void on_tx_complete(ble_fcs_t *p_ble_fcs)
{
  ble_fcs_evt_t event = {.type = BLE_FCS_EVENT_HVX_COMPLETED};
  event_reporter(p_ble_fcs, &event);
}

// -----------------------------------------------------------------------------
static inline bool input_param_check(ble_fcs_t *p_ble_fcs, uint32_t ch, void *p_data, uint16_t len)
{
  return p_data && len
       && (len <= p_ble_fcs->char_config[ch].size_max)
       && (p_ble_fcs->conn_handle != BLE_CONN_HANDLE_INVALID);
}


/*! ---------------------------------------------------------------------------
          EXTERN FUNCTIONS
  --------------------------------------------------------------------------- */
void ble_fcs_init(ble_fcs_t *p_ble_fcs)
{
  uint8_t serv_type = BLE_UUID_TYPE_VENDOR_BEGIN;

  /* Add a Vendor Specific base UUID */
  ret_code_t err_code = sd_ble_uuid_vs_add(p_ble_fcs->base_uuid, &serv_type);
  APP_ERROR_CHECK(err_code);

  ble_uuid_t ble_uuid =
  {
    .type = serv_type,
    .uuid = p_ble_fcs->service_uuid,
  };

  uint16_t service_handle = 0xFFFF;
  err_code = sd_ble_gatts_service_add(BLE_GATTS_SRVC_TYPE_PRIMARY, &ble_uuid, &service_handle);
  APP_ERROR_CHECK(err_code);

  for (uint32_t i=0; i<p_ble_fcs->chars_amount; i++)
  {
    p_ble_fcs->chars[i].uuid = p_ble_fcs->char_config[i].uuid;
    memset(&p_ble_fcs->chars[i].handles, 0xFF, sizeof(ble_gatts_char_handles_t));

    ASSERT(p_ble_fcs->char_config[i].size_min <= p_ble_fcs->char_config[i].size_max);

    ble_add_char_params_t params =
    {
      .uuid = p_ble_fcs->char_config[i].uuid,
      .uuid_type = BLE_UUID_TYPE_VENDOR_BEGIN,
      .init_len = p_ble_fcs->char_config[i].size_min,
      .max_len = p_ble_fcs->char_config[i].size_max,
      .is_var_len = p_ble_fcs->char_config[i].size_max != p_ble_fcs->char_config[i].size_min,
      .char_props.write         = (p_ble_fcs->char_config[i].permittion & WRITE_PERMITTION)? 1:0,
      //.char_props.write_wo_resp = (p_ble_fcs->char_config[i].permittion & WRITE_PERMITTION)? 1:0,
      .char_props.read = (p_ble_fcs->char_config[i].permittion  & READ_PERMITTION)? 1:0,
      .char_props.notify = (p_ble_fcs->char_config[i].permittion & NOTIFY_PERMITTION)? 1:0,
      .write_access = p_ble_fcs->char_config[i].write_access,
      .read_access = p_ble_fcs->char_config[i].read_access,
      .cccd_write_access = p_ble_fcs->char_config[i].cccd_write_access,
      .is_defered_write = p_ble_fcs->char_config[i].permittion & DEFFERED_WRITE,
      .is_defered_read =  p_ble_fcs->char_config[i].permittion & DEFFERED_READ,
      .p_init_value = (p_ble_fcs->char_config[i].permittion & DEFFERED_READ)? 0 : p_ble_fcs->char_config[i].p_read_init_value,
    };
    err_code = characteristic_add(service_handle, &params, &p_ble_fcs->chars[i].handles);
    APP_ERROR_CHECK(err_code);
  }
  nrf_mtx_init(&p_ble_fcs->write_protect_mtx);
  p_ble_fcs->hvx_busy = false;
  p_ble_fcs->conn_handle = BLE_CONN_HANDLE_INVALID;
}


// ----------------------------------------------------------------------------
void ble_fcs_on_ble_evt(ble_evt_t const * p_ble_evt, void * p_context)
{
  NRF_LOG_INFO("evt_id=%d", p_ble_evt->header.evt_id);
  if ((p_context == NULL) || (p_ble_evt == NULL))
  {
    return;
  }

  ble_fcs_t * p_ble_fcs = (ble_fcs_t *)p_context;
  ret_code_t  err_code;

  switch (p_ble_evt->header.evt_id)
  {
    case BLE_GAP_EVT_CONNECTED:
      NRF_LOG_INFO("Peripheral connected");
      on_connected(p_ble_fcs, p_ble_evt);
      break;

    case BLE_GAP_EVT_DISCONNECTED:
    {
      ble_gap_evt_t const * p_gap_evt = &p_ble_evt->evt.gap_evt;
      NRF_LOG_INFO("Peripheral disconnected. conn_handle: 0x%x, reason: 0x%x",
                   p_gap_evt->conn_handle, p_gap_evt->params.disconnected.reason);
      on_disconnected(p_ble_fcs, p_ble_evt);
      break;
    }

    case BLE_GATTS_EVT_RW_AUTHORIZE_REQUEST:
      NRF_LOG_DEBUG("BLE_GATTS_EVT_RW_AUTHORIZE_REQUEST");
      on_authorize_request(p_ble_fcs, p_ble_evt);
      break;

    case BLE_GATTS_EVT_WRITE:
      NRF_LOG_DEBUG("(BLE_GATTS_EVT_WRITE");
      on_write(p_ble_fcs, p_ble_evt);
      break;

    case BLE_GATTS_EVT_HVN_TX_COMPLETE:
      NRF_LOG_DEBUG("BLE_GATTS_EVT_HVN_TX_COMPLETE");
      p_ble_fcs->hvx_busy = false;
      on_tx_complete(p_ble_fcs);
      break;

    case BLE_EVT_USER_MEM_REQUEST:
      sd_ble_user_mem_reply(p_ble_fcs->conn_handle, NULL);
      break;

    default:
      break;
  }
}

//------------------------------------------------------------------------------
bool ble_fcs_channel_data_notify(ble_fcs_t *p_ble_fcs,
                                uint32_t ch,
                                void *data,
                                uint16_t len)
{
  bool retval = false;
  /* sd_ble_gatts_hvx() does not handle correctly buffers of length 0, so they should
   * not be passed into it. If such buffers are passed into, the notifications can
   * turn off by itself. This is undocumented in Nordic's documentation. */
  if (input_param_check(p_ble_fcs, ch, data, len) == false)
  {
    return retval;
  }

  if (nrf_mtx_trylock(&p_ble_fcs->write_protect_mtx))
  {
    uint16_t data_len = len;
    /* Prepare structure for sending the notification */
    ble_gatts_hvx_params_t const hvx_param =
    {
      .type = BLE_GATT_HVX_NOTIFICATION,
      .handle = p_ble_fcs->chars[ch].handles.value_handle,
      .p_data = (const uint8_t*)data,
      .p_len = &data_len,
    };

    ret_code_t err_code = sd_ble_gatts_hvx(p_ble_fcs->conn_handle, &hvx_param);

    if (err_code != NRF_SUCCESS && err_code != NRF_ERROR_RESOURCES)
    {
      /* Unexpected error */
      //TODO it triggered if notification is disabled but application tries to send a packet
      APP_ERROR_CHECK(err_code);
    }

    if (err_code == NRF_SUCCESS)
    {
      retval = true;
    }
    else
    {
      p_ble_fcs->hvx_busy = true;
    }
    nrf_mtx_unlock(&p_ble_fcs->write_protect_mtx);
  }
  return retval;
}



//------------------------------------------------------------------------------
bool ble_fcs_read_reply(ble_fcs_t *p_ble_fcs,
                        uint32_t ch,
                        uint16_t status,
                        void *data,
                        uint16_t len)
{
  if (input_param_check(p_ble_fcs, ch, data, len) == false)
  {
    return false;
  }

  ble_gatts_rw_authorize_reply_params_t  auth_read_params =
  {
    .type = BLE_GATTS_AUTHORIZE_TYPE_READ,
    .params.read =
    {
      .gatt_status = status,
      .offset      = 0,
      .len         = len,
      .p_data      = (const uint8_t*)data,
      .update      = 1,
    },
  };

  ret_code_t err_code = sd_ble_gatts_rw_authorize_reply(p_ble_fcs->conn_handle,
                                                        &auth_read_params);
  APP_ERROR_CHECK(err_code);
  return true;
}


//------------------------------------------------------------------------------
ret_code_t  ble_fcs_channel_data_set(ble_fcs_t *p_ble_fcs,
                                    uint32_t ch,
                                    void *data,
                                    uint16_t len)
{
  if (data && len && (len <= p_ble_fcs->char_config[ch].size_max))
  {
    if (p_ble_fcs->conn_handle == BLE_CONN_HANDLE_INVALID)
    {
      memcpy(p_ble_fcs->char_config[ch].p_read_init_value, data, len);
      p_ble_fcs->chars[ch].fupd = len;
      return NRF_SUCCESS;
    }
  }
  else
  {
    return NRF_ERROR_INVALID_PARAM;
  }

  ble_gatts_value_t gatts_value =
  {
    .len     = len,
    .offset  = 0,
    .p_value = (uint8_t*)data,
  };
  return sd_ble_gatts_value_set(p_ble_fcs->conn_handle, p_ble_fcs->chars[ch].handles.value_handle, &gatts_value);
}


//------------------------------------------------------------------------------
bool ble_fcs_is_tx_busy(ble_fcs_t *p_ble_fcs)
{
  return p_ble_fcs->hvx_busy;
}


#else
void ble_fcs_init(ble_fcs_t *p_ble_fcs) {}
void ble_fcs_on_ble_evt(ble_evt_t const * p_ble_evt, void * p_context){}
bool ble_fcs_channel_data_notify(ble_fcs_t *p_ble_fcs,
                                uint32_t ch,
                                void *data,
                                uint16_t len)
{return true;}
bool ble_fcs_read_reply(ble_fcs_t *p_ble_fcs,
                        uint32_t ch,
                        uint16_t status,
                        void *data,
                        uint16_t len)
{return true;}
ret_code_t  ble_fcs_channel_data_set(ble_fcs_t *p_ble_fcs,
                                    uint32_t ch,
                                    void *data,
                                    uint16_t len)
{return NRF_SUCCESS;}

bool ble_fcs_is_tx_busy(ble_fcs_t *p_ble_fcs) {return false;}

#endif

//------------------------------------------------------------------------------
const char *ble_fcs_event_stringify(ble_fcs_evt_type_t event)
{
  ASSERT(event < BLE_FCS_EVENT_MAX);
  return event_str[event];
}