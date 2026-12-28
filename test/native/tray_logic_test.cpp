#include "../../windows/runner/tray_logic.h"

static_assert(!ShouldNotifyLowBattery(false, true, 10, false));
static_assert(!ShouldNotifyLowBattery(true, false, 10, false));
static_assert(!ShouldNotifyLowBattery(true, true, 20, false));
static_assert(ShouldNotifyLowBattery(true, true, 19, false));
static_assert(!ShouldNotifyLowBattery(true, true, 19, true));
static_assert(!ShouldNotifyLowBattery(true, true, -1, false));
static_assert(!ShouldNotifyLowBattery(true, true, 101, false));
static_assert(ResetLowBatteryNotification(false, true, 10));
static_assert(ResetLowBatteryNotification(true, false, 10));
static_assert(ResetLowBatteryNotification(true, true, 20));
static_assert(!ResetLowBatteryNotification(true, true, 19));
static_assert(!ResetLowBatteryNotification(true, true, -1));

int main() { return 0; }
