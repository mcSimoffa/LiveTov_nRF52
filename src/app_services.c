#include "sdk_common.h"
#include "nrf.h"
#include "nrf_sdh_ble.h"
#include "app_error.h"
#include "ble.h"
#include "ble_err.h"

#include "POF.h"
#include "ble_fcs.h"
#include "squeaker_drv.h"
#include "vibro_drv.h"
#include "battery.h"
#include "temperature.h"
#include "nrf_log_ctrl.h"



#define NRF_LOG_MODULE_NAME   app_serv
#define NRF_LOG_LEVEL         3
#include "nrf_log.h"
NRF_LOG_MODULE_REGISTER();


/*! ---------------------------------------------------------------------------
          DEFINES
  --------------------------------------------------------------------------- */
/*! \brief Base UUID used for FCS Service.
 *
 * UUID = c00ac5e5-6c63-4979-ab48-a7610e88550b
 * */
#define BLE_FCS_SERVICE_UUID_BASE                                                          \
{                                                                                          \
        0x0B, 0x55, 0x88, 0x0e, 0x61, 0xa7, 0x48, 0xab, 0x79, 0x49, 0x63, 0x6c, 0xe5,      \
                0xc5, 0x0a, 0xc0                                                           \
}


#define BLE_FCS_SERVICE_UUID      0x0001
#define  CUSTOM_SOUND_SIZE_MAX    16



/*! ---------------------------------------------------------------------------
          PRIVATE TYPES
  --------------------------------------------------------------------------- */
  /*!
 * \brief Available data channels.
 *
 * \note Do not change the order without checking where it is used.
 */
typedef enum
{
  BLE_FCS_BATTERY_CHANNEL,
  BLE_FCS_TEMPERATURE_CHANNEL,
  BLE_FCS_CONTROL_CHANNEL,
  BLE_FCS_TOTAL_CHANNELS,
} ble_fcs_channel_t;


typedef enum
{
  CMD_FINDME,
  CMD_VIBRO,
  CMD_SOUND,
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
static ble_fcs_char_config_t fcs_config[] =
{
  {
    .uuid = 0x0002,
    .size_min = 3,
    .size_max = 3,
    .permittion = READ_PERMITTION | DEFFERED_READ,
    .read_access = SEC_JUST_WORKS,
  },
  {
    .uuid = 0x0003,
    .size_min = 2,
    .size_max = 2,
    .permittion = READ_PERMITTION,
    .read_access = SEC_JUST_WORKS,
    .p_read_init_value = (uint8_t*)&(int16_t){NO_TEMP_VAL},
  },
  {
    .uuid = 0x0004,
    .size_min = 1,
    .size_max = 68,
    .permittion = WRITE_PERMITTION | NOTIFY_PERMITTION,
    .write_access = SEC_JUST_WORKS,
    .cccd_write_access = SEC_JUST_WORKS,
  },
};


BLE_FCS_DEF(m_fcs, BLE_FCS_SERVICE_UUID_BASE, BLE_FCS_SERVICE_UUID, fcs_config, ARRAY_SIZE(fcs_config));


static const sound_note_t find_me_sound[] =
{
  {50, 3480},
  {20, 0},
  {50, 3500},
  {20, 0},
  {50, 3480},
  {20, 0},
  {50, 3500},
};

static sound_note_t custom_sound[CUSTOM_SOUND_SIZE_MAX];

/*! ---------------------------------------------------------------------------
          PRIVATE FUNCTIONS
  --------------------------------------------------------------------------- */
static void command_parser(const uint8_t *data, uint16_t size)
{
  cmd_retcode_t rc = RETCODE_OK;
  switch (data[0])
  {
    case CMD_FINDME:
      if (size != 0x01)
      {
        rc = RETCODE_INVALID_CMD_SIZE;
        break;
      }
      squeker_Play(find_me_sound, ARRAY_SIZE(find_me_sound));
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

    case CMD_SOUND:
      if ((size % sizeof(sound_note_t) != 1)
        || (size / sizeof(sound_note_t) > CUSTOM_SOUND_SIZE_MAX))
      {
        rc = RETCODE_INVALID_CMD_SIZE;
      }
      memcpy(custom_sound, &data[1], size - 1);
      squeker_Play(custom_sound, size / sizeof(sound_note_t));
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
static void batt_voltage_callback(uint16_t mv, bat_lvl_t pof_level)
{
  typedef struct
  {
    uint16_t mv;
    uint8_t pof;
  } __attribute((packed)) batt_info_t;

  batt_info_t batt_info =
  {
    .mv = mv,
    .pof = pof_level,
  };

  bool res = ble_fcs_read_reply(&m_fcs,
                    BLE_FCS_BATTERY_CHANNEL,
                    BLE_GATT_STATUS_SUCCESS,
                    &batt_info,
                    sizeof(batt_info_t));
  NRF_LOG_INFO("Reply result %d. Mv=%d Pof level=%d", res, batt_info.mv, batt_info.pof);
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
      battery_get_voltage(batt_voltage_callback);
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


// -----------------------------------------------------------------------------
static void temperature_cb(int16_t _tempr)
{
  int16_t tempr = _tempr;
  ret_code_t ret = ble_fcs_channel_data_set(&m_fcs,
                                BLE_FCS_TEMPERATURE_CHANNEL,
                                &tempr, sizeof(uint16_t));
  NRF_LOG_INFO("Ret_code=%d",ret);
}
TEMPERATURE_MEA_HANDLER_REGISTER(temperature_cb, 0);



/*! ---------------------------------------------------------------------------
          EXTERN FUNCTIONS
  --------------------------------------------------------------------------- */
/*! \brief Function for application main entry.
 */
/*! \brief Function for initializing services that will be used by the application.
 */
void app_services_init(void)
{
  battery_Startup();
  ble_fcs_init(&m_fcs);
}
