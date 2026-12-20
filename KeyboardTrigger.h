#pragma once
#include "SmartThingsManager.h"
#include "UpdateManager.h"

namespace SA
{
  class SABleKeyboard;
  class KeyboardTrigger : public IUpdatable
  {
  public:
    KeyboardTrigger(SABleKeyboard& keyboard, const char* triggeringDeviceID);

  protected:
    virtual void OnTriggered() = 0;
    SABleKeyboard& m_keyboard;

  private:
    virtual void Update() override;

    const char* m_triggeringDeviceID = nullptr;
    bool m_isSwitchOn = false;
    SmartThingsManager::ListenerHandle m_listener;
  };
}
