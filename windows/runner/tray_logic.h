#ifndef RUNNER_TRAY_LOGIC_H_
#define RUNNER_TRAY_LOGIC_H_

constexpr bool ResetLowBatteryNotification(bool connected, bool wireless,
                                           int battery) {
  return !connected || !wireless || battery >= 20;
}

constexpr bool ShouldNotifyLowBattery(bool connected, bool wireless,
                                      int battery, bool already_notified) {
  return connected && wireless && battery >= 0 && battery < 20 &&
         !already_notified;
}
#endif  // RUNNER_TRAY_LOGIC_H_
