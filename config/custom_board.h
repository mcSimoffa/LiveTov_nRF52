#ifndef BOARD_CUSTOM_H
#define BOARD_CUSTOM_H

#ifdef __cplusplus
extern "C" {
#endif

// HTS HW configuration
#define GREEN_LED       10
#define BLUE_LED        4

#define CHARGE_PUMP     06

// How many switches this module supports
#define MAX_SW_NUM      2

// Tthe event queue size for the swithc events
#define ISW_EVQ_SIZE    8
#define SIDE_SWITCH     21
#define DOME_SWITCH     18

#define DPS_PWR         16    //revert for controlling p-MOSFET gate
#define DPS_IRQ_PIN     12
#define DPS_I2C_SCL     14
#define DPS_I2C_SDA     15
#define DPS_I2C_ADDRESS 0x22

#ifdef __cplusplus
}
#endif

#endif // BOARD_CUSTOM_H
