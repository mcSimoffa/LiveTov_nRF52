#ifndef SYS_ALIVE_H
#define SYS_ALIVE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
/*!
 * \brief To preventing enter to the sleep until all events not handled
 * When some event is occurred then application needs to one more main cycle to this event handle.
 * This functional provide one central interfecer for all modules to manage the sleep permittion
 */
 
/*!
 * \brief Postpone enter to the light sleep mode for one main loop pass.
 * A good way to invoke this function always when any Finite State Machine (FSM) changed own state
 * or one or more unhandled events are existed. The application handles it before light sleep enter.
 */
void PWR_SleepLock(void);

/*!
 * \brief Check light sleep permission
 *        Application should enter to the sleep only if return true.
 * \return true - sleep is allowed, false - sleep is prohibited
 */
bool PWR_CheckSleepEn(void);

#ifdef __cplusplus
}
#endif

#endif // SYS_ALIVE_H
