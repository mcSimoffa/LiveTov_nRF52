
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/*! \brief Base UUID used for FCS Service.
 *
 * UUID = c00ac5e5-6c63-4979-ab48-a7610e88550b
 * */
#define BLE_FCS_SERVICE_UUID_BASE                                                          \
{                                                                                          \
        0x0B, 0x55, 0x88, 0x0e, 0x61, 0xa7, 0x48, 0xab, 0x79, 0x49, 0x63, 0x6c, 0xe5,      \
                0xc5, 0x0a, 0xc0                                                           \
}

/*!
 * \brief Available data channels.
 *
 * \note Do not change the order without checking where it is used.
 */
typedef enum
{
  BLE_FCS_BATTERY_CHANNEL,
  BLE_FCS_CONTROL_CHANNEL,
  BLE_FCS_TOTAL_CHANNELS,
} ble_fcs_channel_t;

#define BLE_FCS_SERVICE_UUID    0x0001

#define BLE_FCS_CHAR_CONFIG(_name)                    \
static const ble_fcs_char_config_t _name[] =          \
{                                                     \
  {                                                   \
    .uuid = 0x0002,                                   \
    .size_min = 2,                                    \
    .size_max = 2,                                    \
    .permittion = READ_PERMITTION | DEFFERED_READ,    \
    .read_access = SEC_OPEN,                          \
    .p_read_init_value = (uint8_t*)&(uint8_t[2]){},   \
  },                                                  \
  {                                                   \
    .uuid = 0x0003,                                   \
    .size_min = 2,                                    \
    .size_max = 8,                                    \
    .permittion = WRITE_PERMITTION | NOTIFY_PERMITTION,\
    .write_access = SEC_OPEN,                         \
    .cccd_write_access = SEC_OPEN,                    \
  },                                                  \
}


#ifdef __cplusplus
}
#endif

