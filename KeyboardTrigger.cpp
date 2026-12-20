#include "KeyboardTrigger.h"
#include <SABleKeyboard.h>

namespace SA
{
  KeyboardTrigger::KeyboardTrigger(SABleKeyboard& keyboard, const char* triggeringDeviceID)
    : IUpdatable(Bucket::Update, false)
    , m_keyboard(keyboard)
    , m_triggeringDeviceID(triggeringDeviceID)
  {
    SetUpdatesEnabled(false);
    const auto onSwitchChanged = [this](bool enabled)
    {
      if (m_isSwitchOn == enabled)
      {
        return;
      }

      m_isSwitchOn = enabled;
      SetUpdatesEnabled(enabled);
    };

    m_listener = SmartThingsManager::Get().RegisterValueChanged<bool>(m_triggeringDeviceID, "switch/switch/value", onSwitchChanged, true);
    ASSERT(m_listener.IsValid());
  }

  void KeyboardTrigger::Update()
  {
    if (!m_keyboard.IsAuthenticated())
    {
      return;
    }

    SetUpdatesEnabled(false);
    OnTriggered();
    SmartThingsManager::Get().SetSwitchValue(m_triggeringDeviceID, false);
  }
}
