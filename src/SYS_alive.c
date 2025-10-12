#include "sdk_common.h"

static bool sleepLock = false;

//------------------------------------------------------------------------------
void PWR_SleepLock(void)
{
  sleepLock = true;
}

//------------------------------------------------------------------------------
bool PWR_CheckSleepEn()
{
  bool retval = !sleepLock;
  sleepLock = false;
  return retval;
}