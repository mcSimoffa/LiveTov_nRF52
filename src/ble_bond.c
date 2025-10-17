#include "nordic_common.h"
#include "nrf.h"
#include "app_error.h"
#include "ble.h"
#include "ble_err.h"
#include "ble_hci.h"
#include "ble_srv_common.h"
#include "ble_advdata.h"
#include "ble_conn_params.h"

#include "nrf_sdh.h"
#include "nrf_sdh_ble.h"
#include "nrf_ble_gatt.h"


#include "nrf_log_ctrl.h"

#include "peer_manager.h"
#include "peer_manager_handler.h"


#define NRF_LOG_MODULE_NAME   app_ble
#define NRF_LOG_LEVEL         3
#include "nrf_log.h"
NRF_LOG_MODULE_REGISTER();


/*! ---------------------------------------------------------------------------
          DEFINES
  --------------------------------------------------------------------------- */
#define DEVICE_NAME                     "LiveToy"                               /**< Name of device. Will be included in the advertising data. */

#define APP_BLE_OBSERVER_PRIO           3                                       /**< Application's BLE observer priority. You shouldn't need to modify this value. */
#define APP_BLE_CONN_CFG_TAG            1                                       /**< A tag identifying the SoftDevice BLE configuration. */

#define APP_ADV_INTERVAL                3000                                      /**< The advertising interval (in units of 0.625 ms; this value corresponds to 40 ms). */
#define APP_ADV_DURATION                BLE_GAP_ADV_TIMEOUT_GENERAL_UNLIMITED   /**< The advertising time-out (in units of seconds). When set to 0, we will never time out. */


#define MIN_CONN_INTERVAL               MSEC_TO_UNITS(40, UNIT_1_25_MS)        /**< Minimum acceptable connection interval */
#define MAX_CONN_INTERVAL               MSEC_TO_UNITS(500, UNIT_1_25_MS)        /**< Maximum acceptable connection interval */
#define SLAVE_LATENCY                   1                                       /**< Slave latency. */
#define CONN_SUP_TIMEOUT                MSEC_TO_UNITS(4000, UNIT_10_MS)         /**< Connection supervisory time-out (4 seconds). */

#define FIRST_CONN_PARAMS_UPDATE_DELAY  APP_TIMER_TICKS(20000)                  /**< Time from initiating event (connect or start of notification) to first time sd_ble_gap_conn_param_update is called (15 seconds). */
#define NEXT_CONN_PARAMS_UPDATE_DELAY   APP_TIMER_TICKS(5000)                   /**< Time between each call to sd_ble_gap_conn_param_update after the first call (5 seconds). */
#define MAX_CONN_PARAMS_UPDATE_COUNT    3                                       /**< Number of attempts before giving up the connection parameter negotiation. */

#define SEC_PARAM_BOND                  1                                       /**< Perform bonding. */
#define SEC_PARAM_MITM                  1                                       /**< Man In The Middle protection not required. */
#define SEC_PARAM_LESC                  0                                       /**< LE Secure Connections not enabled. */
#define SEC_PARAM_KEYPRESS              0                                       /**< Keypress notifications not enabled. */
#define SEC_PARAM_IO_CAPABILITIES       BLE_GAP_IO_CAPS_DISPLAY_ONLY            /**< No I/O capabilities. */
#define SEC_PARAM_OOB                   0                                       /**< Out Of Band data not available. */
#define SEC_PARAM_MIN_KEY_SIZE          7                                       /**< Minimum encryption key size. */
#define SEC_PARAM_MAX_KEY_SIZE          16                                      /**< Maximum encryption key size. */
#define STATIC_PASSKEY                  "123456"



/*! ---------------------------------------------------------------------------
          LOCAL VARIABLES
  --------------------------------------------------------------------------- */
NRF_BLE_GATT_DEF(m_gatt);

static uint16_t m_conn_handle   = BLE_CONN_HANDLE_INVALID; 
static uint8_t m_adv_handle     = BLE_GAP_ADV_SET_HANDLE_NOT_SET;
static pm_peer_id_t m_peer_to_be_deleted = PM_PEER_ID_INVALID;


/*! \brief Struct that contains pointers to the encoded advertising data. */
static ble_gap_adv_data_t m_adv_data =
{
  .adv_data =
  {
    .p_data = (uint8_t*)(uint8_t[BLE_GAP_ADV_SET_DATA_SIZE_MAX]){},
    .len    = BLE_GAP_ADV_SET_DATA_SIZE_MAX
  },
  .scan_rsp_data =
  {
    .p_data =(uint8_t*)(uint8_t[BLE_GAP_ADV_SET_DATA_SIZE_MAX]){},
    .len    = BLE_GAP_ADV_SET_DATA_SIZE_MAX,
  }
};



/*! ---------------------------------------------------------------------------
          PRIVATE FUNCTIONS
  --------------------------------------------------------------------------- */
/**@brief Clear bond information from persistent storage.
 */
static void delete_bonds(void)
{
    ret_code_t err_code;
    NRF_LOG_INFO("Erase bonds!");
    err_code = pm_peers_delete();
    APP_ERROR_CHECK(err_code);
}


/*! \brief Function for starting advertising.
 */
static void advertising_start(bool erase_bonds)
{
#ifndef DISABLE_SD
  if (erase_bonds == true)
  {
      delete_bonds();
      // Advertising is started by PM_EVT_PEERS_DELETE_SUCCEEDED event.
  }
  else
  {
    ret_code_t err_code = sd_ble_gap_adv_start(m_adv_handle, APP_BLE_CONN_CFG_TAG);
    APP_ERROR_CHECK(err_code);
    NRF_LOG_INFO("Advertising started");
  }
#endif
}



/*! \brief Function for the GAP initialization.
 *
 * \details This function sets up all the necessary GAP (Generic Access Profile) parameters of the
 *          device including the device name, appearance, and the preferred connection parameters.
 */
static void gap_params_init(void)
{
  ret_code_t              err_code;
  ble_gap_conn_params_t   gap_conn_params;
  ble_gap_conn_sec_mode_t sec_mode;

  BLE_GAP_CONN_SEC_MODE_SET_OPEN(&sec_mode);

  err_code = sd_ble_gap_device_name_set(&sec_mode,
                                        (const uint8_t *)DEVICE_NAME,
                                        strlen(DEVICE_NAME));
  APP_ERROR_CHECK(err_code);

  memset(&gap_conn_params, 0, sizeof(gap_conn_params));

  gap_conn_params.min_conn_interval = MIN_CONN_INTERVAL;
  gap_conn_params.max_conn_interval = MAX_CONN_INTERVAL;
  gap_conn_params.slave_latency     = SLAVE_LATENCY;
  gap_conn_params.conn_sup_timeout  = CONN_SUP_TIMEOUT;

  err_code = sd_ble_gap_ppcp_set(&gap_conn_params);
  APP_ERROR_CHECK(err_code);
}


/*! -----------------------------------------------------------------------------
   \brief Function for handling events from the GATT library.
 */
static void gatt_evt_handler(nrf_ble_gatt_t *gatt, nrf_ble_gatt_evt_t const *evt)
{
  NRF_LOG_INFO("%s: BLE GATT event 0x%X", __func__, evt->evt_id);
  // Put here MTU handling for example
}


/*! \brief Function for initializing the GATT module.
 */
static void gatt_init(void)
{
    ret_code_t err_code = nrf_ble_gatt_init(&m_gatt, gatt_evt_handler);
    APP_ERROR_CHECK(err_code);
}


/*! \brief Function for initializing the Advertising functionality.
 *
 * \details Encodes the required advertising data and passes it to the stack.
 *          Also builds a structure to be passed to the stack when starting advertising.
 */
static void advertising_init(void)
{
  ret_code_t    err_code;
  ble_advdata_t advdata;
  ble_advdata_t srdata;

  #define APP_COMPANY_IDENTIFIER          0x0059        ///< Nordic Semiconductor Indentifier
  static uint8_t  manufDataPayload = 1;
  static ble_advdata_manuf_data_t manuf_specific_data =
  {
    .company_identifier = APP_COMPANY_IDENTIFIER,
    .data.p_data = &manufDataPayload,
    .data.size = sizeof(uint8_t),
  };

  // Build and set advertising data.
  memset(&advdata, 0, sizeof(advdata));

  advdata.name_type          = BLE_ADVDATA_FULL_NAME;
  advdata.include_appearance = false;
  advdata.flags              = BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE;
  advdata.p_manuf_specific_data = &manuf_specific_data;

  memset(&srdata, 0, sizeof(srdata));
  srdata.uuids_complete.uuid_cnt = 0;
  srdata.uuids_complete.p_uuids  = NULL;

  err_code = ble_advdata_encode(&advdata, m_adv_data.adv_data.p_data, &m_adv_data.adv_data.len);
  APP_ERROR_CHECK(err_code);

  err_code = ble_advdata_encode(&srdata, m_adv_data.scan_rsp_data.p_data, &m_adv_data.scan_rsp_data.len);
  APP_ERROR_CHECK(err_code);

  ble_gap_adv_params_t adv_params;

  // Set advertising parameters.
  memset(&adv_params, 0, sizeof(adv_params));

  adv_params.primary_phy     = BLE_GAP_PHY_1MBPS;
  adv_params.duration        = APP_ADV_DURATION;
  adv_params.properties.type = BLE_GAP_ADV_TYPE_CONNECTABLE_SCANNABLE_UNDIRECTED;
  adv_params.p_peer_addr     = NULL;
  adv_params.filter_policy   = BLE_GAP_ADV_FP_ANY;
  adv_params.interval        = APP_ADV_INTERVAL;

  err_code = sd_ble_gap_adv_set_configure(&m_adv_handle, &m_adv_data, &adv_params);
  APP_ERROR_CHECK(err_code);



// ----------------------------------------------------------------------------
static void app_fcs_evt_handler(ble_fcs_t *p_ble_rtd, ble_fcs_evt_t *p_evt)
{
  NRF_LOG_INFO("event %s. Channel #%d", ble_fcs_event_stringify(p_evt->type), p_evt->channel);
  switch (p_evt->type)
  {
    case BLE_FCS_EVENT_CCCD_CHANGED:
      NRF_LOG_INFO("%s", p_evt->op.cccd_changed.enabled? "En":"Dis");
      break;

    case BLE_FCS_EVENT_WRITE:
    case BLE_FCS_EVENT_WRITE_REQUEST:
      NRF_LOG_INFO("%d bytes", p_evt->op.rd_wr.size);
      NRF_LOG_HEXDUMP_INFO(p_evt->op.rd_wr.p_data, p_evt->op.rd_wr.size);
      break;

    case BLE_FCS_EVENT_READ_REQUEST:
    {
      uint8_t mock[2] ={0x55, 0x24};
      ble_fcs_read_reply(&m_fcs,
                        p_evt->channel,
                        BLE_GATT_STATUS_SUCCESS,
                        mock,
                        sizeof(mock));
      break;
    }

    default:
      break;
  }
}
BLE_FCS_HANDLER_REGISTER(0, app_fcs_evt_handler);


/*! \brief Function for initializing services that will be used by the application.
 */
static void services_init(void)
{
  ble_fcs_init(&m_fcs);
}


/*! \brief Function for handling the Connection Parameters Module.
 *
 * \details This function will be called for all events in the Connection Parameters Module that
 *          are passed to the application.
 *
 * \note All this function does is to disconnect. This could have been done by simply
 *       setting the disconnect_on_fail config parameter, but instead we use the event
 *       handler mechanism to demonstrate its use.
 *
 * \param[in] p_evt  Event received from the Connection Parameters Module.
 */
static void on_conn_params_evt(ble_conn_params_evt_t * p_evt)
{
  ret_code_t err_code;

  if (p_evt->evt_type == BLE_CONN_PARAMS_EVT_FAILED)
  {
      err_code = sd_ble_gap_disconnect(m_conn_handle, BLE_HCI_CONN_INTERVAL_UNACCEPTABLE);
      APP_ERROR_CHECK(err_code);
  }
}


/*! \brief Function for handling a Connection Parameters error.
 *
 * \param[in] nrf_error  Error code containing information about what went wrong.
 */
static void conn_params_error_handler(uint32_t nrf_error)
{
    APP_ERROR_HANDLER(nrf_error);
}


/*! \brief Function for initializing the Connection Parameters module.
 */
static void conn_params_init(void)
{
  ret_code_t             err_code;
  ble_conn_params_init_t cp_init;

  memset(&cp_init, 0, sizeof(cp_init));

  cp_init.p_conn_params                  = NULL;
  cp_init.first_conn_params_update_delay = FIRST_CONN_PARAMS_UPDATE_DELAY;
  cp_init.next_conn_params_update_delay  = NEXT_CONN_PARAMS_UPDATE_DELAY;
  cp_init.max_conn_params_update_count   = MAX_CONN_PARAMS_UPDATE_COUNT;
  cp_init.start_on_notify_cccd_handle    = BLE_GATT_HANDLE_INVALID;
  cp_init.disconnect_on_fail             = false;
  cp_init.evt_handler                    = on_conn_params_evt;
  cp_init.error_handler                  = conn_params_error_handler;

  err_code = ble_conn_params_init(&cp_init);
  APP_ERROR_CHECK(err_code);
}



/*! \brief Function for handling BLE events.
 *
 * \param[in]   p_ble_evt   Bluetooth stack event.
 * \param[in]   p_context   Unused.
 */
static void ble_evt_handler(ble_evt_t const * p_ble_evt, void * p_context)
{
  ret_code_t err_code;

  switch (p_ble_evt->header.evt_id)
  {
    case BLE_GAP_EVT_CONNECTED:
      NRF_LOG_INFO("Connected");
      is_adv_in_process = false;
      m_conn_handle = p_ble_evt->evt.gap_evt.conn_handle;
      err_code = pm_conn_secure(p_ble_evt->evt.gap_evt.conn_handle, false);
      if (err_code != NRF_ERROR_BUSY)
      {
          APP_ERROR_CHECK(err_code);
      }
      break;

    case BLE_GAP_EVT_DISCONNECTED:
      NRF_LOG_INFO("Disconnected");
      m_conn_handle = BLE_CONN_HANDLE_INVALID;
      if (m_peer_to_be_deleted != PM_PEER_ID_INVALID)
      {
          err_code = pm_peer_delete(m_peer_to_be_deleted);
          APP_ERROR_CHECK(err_code);
          NRF_LOG_INFO("Collector's bond deleted");
          m_peer_to_be_deleted = PM_PEER_ID_INVALID;
      }
      else
      {
        advertising_start(false);
      }
      break;

    case BLE_GAP_EVT_PHY_UPDATE_REQUEST:
    {
        NRF_LOG_INFO("PHY update request.");
        ble_gap_phys_t const phys =
        {
            .rx_phys = BLE_GAP_PHY_AUTO,
            .tx_phys = BLE_GAP_PHY_AUTO,
        };
        err_code = sd_ble_gap_phy_update(p_ble_evt->evt.gap_evt.conn_handle, &phys);
        APP_ERROR_CHECK(err_code);
    } break;

    case BLE_GATTS_EVT_SYS_ATTR_MISSING:
        // No system attributes have been stored.
        err_code = sd_ble_gatts_sys_attr_set(m_conn_handle, NULL, 0, 0);
        APP_ERROR_CHECK(err_code);
        break;

    case BLE_GAP_EVT_SEC_PARAMS_REQUEST:
        NRF_LOG_DEBUG("BLE_GAP_EVT_SEC_PARAMS_REQUEST");
        break;

    case BLE_GAP_EVT_AUTH_KEY_REQUEST:
        NRF_LOG_INFO("BLE_GAP_EVT_AUTH_KEY_REQUEST");
        break;

    case BLE_GAP_EVT_LESC_DHKEY_REQUEST:
        NRF_LOG_INFO("BLE_GAP_EVT_LESC_DHKEY_REQUEST");
        break;

     case BLE_GAP_EVT_AUTH_STATUS:
         NRF_LOG_INFO("BLE_GAP_EVT_AUTH_STATUS: status=0x%x bond=0x%x lv4: %d kdist_own:0x%x kdist_peer:0x%x",
                      p_ble_evt->evt.gap_evt.params.auth_status.auth_status,
                      p_ble_evt->evt.gap_evt.params.auth_status.bonded,
                      p_ble_evt->evt.gap_evt.params.auth_status.sm1_levels.lv4,
                      *((uint8_t *)&p_ble_evt->evt.gap_evt.params.auth_status.kdist_own),
                      *((uint8_t *)&p_ble_evt->evt.gap_evt.params.auth_status.kdist_peer));
        break;

    case BLE_GATTC_EVT_TIMEOUT:
        // Disconnect on GATT Client timeout event.
        NRF_LOG_DEBUG("GATT Client Timeout.");
        err_code = sd_ble_gap_disconnect(p_ble_evt->evt.gattc_evt.conn_handle,
                                         BLE_HCI_REMOTE_USER_TERMINATED_CONNECTION);
        APP_ERROR_CHECK(err_code);
        break;

    case BLE_GATTS_EVT_TIMEOUT:
        // Disconnect on GATT Server timeout event.
        NRF_LOG_DEBUG("GATT Server Timeout.");
        err_code = sd_ble_gap_disconnect(p_ble_evt->evt.gatts_evt.conn_handle,
                                         BLE_HCI_REMOTE_USER_TERMINATED_CONNECTION);
        APP_ERROR_CHECK(err_code);
        break;

    default:
        // No implementation needed.
        break;
  }
  ble_fcs_on_ble_evt(p_ble_evt, (void*)&m_fcs);
}
NRF_SDH_BLE_OBSERVER(m_ble_observer, APP_BLE_OBSERVER_PRIO, ble_evt_handler, NULL);



/*! \brief Function for initializing the BLE stack.
 *
 * \details Initializes the SoftDevice and the BLE event interrupt.
 */
static void ble_stack_init(void)
{
  ret_code_t err_code;

  err_code = nrf_sdh_enable_request();
  APP_ERROR_CHECK(err_code);

  // Configure the BLE stack using the default settings.
  // Fetch the start address of the application RAM.
  uint32_t ram_start = 0;
  err_code = nrf_sdh_ble_default_cfg_set(APP_BLE_CONN_CFG_TAG, &ram_start);
  APP_ERROR_CHECK(err_code);

  // Enable BLE stack.
  err_code = nrf_sdh_ble_enable(&ram_start);
  APP_ERROR_CHECK(err_code);
}


/*! \brief Set static passkey 6 digits.
 */
static void enable_passkey(void)
{
  ble_opt_t  option =
  {
    gap_opt.passkey.p_passkey = (uint8_t *)STATIC_PASSKEY,
  };

  ret_code_t err_code = sd_ble_opt_set(BLE_GAP_OPT_PASSKEY, &option);
  APP_ERROR_CHECK(err_code);
}


/*! \brief Function for handling Peer Manager events.
 *
 * \param[in] p_evt  Peer Manager event.
 */
static void pm_evt_handler(pm_evt_t const * p_evt)
{
    pm_handler_on_pm_evt(p_evt);
    pm_handler_disconnect_on_sec_failure(p_evt);
    pm_handler_flash_clean(p_evt);

    NRF_LOG_INFO("PM event %d", p_evt->evt_id);
    switch (p_evt->evt_id)
    {
      case PM_EVT_CONN_SEC_FAILED:
      {
        ret_code_t err_code = pm_peer_id_get(m_conn_handle, &m_peer_to_be_deleted);
        APP_ERROR_CHECK(err_code);
        NRF_LOG_INFO("PM secure connection failed. Peer %d will deleted", m_peer_to_be_deleted);
        m_conn_handle = BLE_CONN_HANDLE_INVALID;
        break;
      }

      case PM_EVT_PEER_DELETE_SUCCEEDED:  //FALLTHROUGH
      case PM_EVT_PEERS_DELETE_SUCCEEDED:
        advertising_start(false);
        break;

      default:
        break;
    }
}


// -----------------------------------------------------------------------------
static void peer_manager_init(void)
{
    ble_gap_sec_params_t sec_param;
    ret_code_t           err_code;

    err_code = pm_init();
    APP_ERROR_CHECK(err_code);

    memset(&sec_param, 0, sizeof(ble_gap_sec_params_t));

    // Security parameters to be used for all security procedures.
    sec_param.bond           = SEC_PARAM_BOND;
    sec_param.mitm           = SEC_PARAM_MITM;
    sec_param.lesc           = SEC_PARAM_LESC;
    sec_param.keypress       = SEC_PARAM_KEYPRESS;
    sec_param.io_caps        = SEC_PARAM_IO_CAPABILITIES;
    sec_param.oob            = SEC_PARAM_OOB;
    sec_param.min_key_size   = SEC_PARAM_MIN_KEY_SIZE;
    sec_param.max_key_size   = SEC_PARAM_MAX_KEY_SIZE;
    sec_param.kdist_own.enc  = 1;
    sec_param.kdist_own.id   = 1;
    sec_param.kdist_peer.enc = 1;
    sec_param.kdist_peer.id  = 1;

    err_code = pm_sec_params_set(&sec_param);
    APP_ERROR_CHECK(err_code);

    err_code = pm_register(pm_evt_handler);
    APP_ERROR_CHECK(err_code);
    enable_passkey();
}




/*! ---------------------------------------------------------------------------
          EXTERN FUNCTIONS
  --------------------------------------------------------------------------- */
/*! \brief Function for application main entry.
 */
void app_ble_init(void)
{
#ifndef DISABLE_SD
  ble_stack_init();
  gap_params_init();
  gatt_init();
  services_init();
  advertising_init();
  conn_params_init();
  peer_manager_init();
#endif
}

void app_ble_start(void)
{
  advertising_start(false);
  // Start execution.
  NRF_LOG_INFO("Live Toy");
}
