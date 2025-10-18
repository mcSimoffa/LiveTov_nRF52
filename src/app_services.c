#include "nordic_common.h"
#include "nrf.h"
#include "nrf_sdh_ble.h"
#include "app_error.h"
#include "ble.h"
#include "ble_err.h"

#include "fcs_config.h"
#include "ble_fcs.h"
#include "squeaker_drv.h"
#include "vibro_drv.h"

#include "nrf_log_ctrl.h"



#define NRF_LOG_MODULE_NAME   app_serv
#define NRF_LOG_LEVEL         3
#include "nrf_log.h"
NRF_LOG_MODULE_REGISTER();


/*! ---------------------------------------------------------------------------
          DEFINES
  --------------------------------------------------------------------------- */


typedef enum
{
  CMD_SOUND,
  CMD_VIBRO,
  CMD_LED,
} custom_cmd_t;

typedef enum
{
  RETCODE_OK,
  RETCODE_UNKNOWN_CMD,
  RETCODE_INVALID_CMD_SIZE,
  RETCODE_INVALID_PARAM,
  
} cmd_retcode_t;

typedef struct
{
  uint8_t       cmd;
  cmd_retcode_t retcode;
} cmd_answer_t;

/*! ---------------------------------------------------------------------------
          LOCAL VARIABLES
  --------------------------------------------------------------------------- */
BLE_FCS_CHAR_CONFIG(fcs_config);
BLE_FCS_DEF(m_fcs, BLE_FCS_SERVICE_UUID_BASE, BLE_FCS_SERVICE_UUID, fcs_config, ARRAY_SIZE(fcs_config));


static const sound_note_t pi_pi_pi_sound[] =
{
  {50, 3480},
  {20, 0},
  {50, 3500},
  {20, 0},
  {50, 3480},
  {20, 0},
  {50, 3500},
};

/*! ---------------------------------------------------------------------------
          PRIVATE FUNCTIONS
  --------------------------------------------------------------------------- */
static void command_parser(const uint8_t *data, uint16_t size)
{
  cmd_retcode_t rc = RETCODE_OK;
  switch (data[0])
  {
    case CMD_SOUND:
      if (size != 0x01)
      {
        rc = RETCODE_INVALID_CMD_SIZE;
        break;
      }
      squeker_Play(pi_pi_pi_sound, ARRAY_SIZE(pi_pi_pi_sound));
      break;

    case CMD_VIBRO:
      if (size != 0x03)
      {
        rc = RETCODE_INVALID_CMD_SIZE;
        break;
      }
      uint16_t *p_dur = (uint16_t*)&data[1];
      if (*p_dur > 5000)
      {
        rc = RETCODE_INVALID_PARAM;
        break;
      }
      vibro_Run(*p_dur);
      break;

    default:
      rc = RETCODE_UNKNOWN_CMD;
      break;
  }

  // answer compose
  cmd_answer_t answer =
  {
    .cmd = data[0],
    .retcode = rc,
  };
  ble_fcs_channel_data_notify(&m_fcs, BLE_FCS_CONTROL_CHANNEL, &answer, sizeof(answer));
}


// -----------------------------------------------------------------------------
static void app_fcs_evt_handler(ble_fcs_t *p_fcs, ble_fcs_evt_t *p_evt)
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
      command_parser(p_evt->op.rd_wr.p_data, p_evt->op.rd_wr.size);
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


/*! \brief Function for handling BLE events.
 *
 * \param[in]   p_ble_evt   Bluetooth stack event.
 * \param[in]   p_context   Unused.
 */
static void ble_evt_handler(ble_evt_t const * p_ble_evt, void * p_context)
{
  ble_fcs_on_ble_evt(p_ble_evt, (void*)&m_fcs);
}
NRF_SDH_BLE_OBSERVER(m_ble_observer, 3, ble_evt_handler, NULL);



/*! ---------------------------------------------------------------------------
          EXTERN FUNCTIONS
  --------------------------------------------------------------------------- */
/*! \brief Function for application main entry.
 */
/*! \brief Function for initializing services that will be used by the application.
 */
void app_services_init(void)
{
  ble_fcs_init(&m_fcs);
}
