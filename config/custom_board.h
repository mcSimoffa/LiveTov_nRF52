#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// LED configurations
#define GREEN_LED       10
#define BLUE_LED        4
#define CHARGE_PUMP     06

// Button configurations
#define MAX_SW_NUM      2

// Tthe event queue size for the swithc events
#define ISW_EVQ_SIZE    8
#define SIDE_SWITCH     21
#define DOME_SWITCH     18  // not used


// Peripheral devices pins
#define SQUECKER_PIN    12
#define VIBRO_MOTOR_PIN 16    //revert for controlling p-MOSFET gate
#define AVAILABLE_1     14
#define AVAILABLE_2     15


#ifdef __cplusplus
}
#endif
