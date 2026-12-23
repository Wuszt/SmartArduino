#include "TVModeDetector.h"
#include "Config.h"
#include "Utils.h"

namespace SA
{
  TVModeDetector::TVModeDetector()
    : IUpdatable(Bucket::Update)
  {
    SetUpdatesEnabled(false);

    const auto onPowerChanged = [this](bool isOn)
    {
      m_isTVOn = isOn;
      SetUpdatesEnabled(isOn);
      UpdateTVMode();
    };

    const auto onChannelChanged = [this](const char* channelName)
    {
      m_isChannelNameEmpty = channelName[0] == '\0';
      UpdateTVMode();
    };

    const auto onSourceChanged = [this](const char* source)
    {
      m_isHDMI1 = Utils::StrCmpIgnoreCase(source, "HDMI1");
      UpdateTVMode();
    };

    constexpr const char* powerKey = "switch/switch/value";
    constexpr const char* channelKey = "tvChannel/tvChannelName/value";
    constexpr const char* sourceKey = "samsungvd.mediaInputSource/inputSource/value";
    auto& manager = SmartThingsManager::Get();
    m_powerListener = manager.RegisterValueChanged<bool>(Config::c_TVDeviceID, powerKey, onPowerChanged, false);
    ASSERT(m_powerListener.IsValid());
    m_channelListener = manager.RegisterValueChanged<const char*>(Config::c_TVDeviceID, channelKey, onChannelChanged, false);
    ASSERT(m_channelListener.IsValid());
    m_sourceListener = manager.RegisterValueChanged<const char*>(Config::c_TVDeviceID, sourceKey, onSourceChanged, false);
    ASSERT(m_sourceListener.IsValid());

    // Seed all three listeners from one snapshot, applying power last to evaluate the complete state.
    m_isEnabled = manager.IsSwitchEnabled(Config::c_outputDeviceID, true);
    const StringDict states = manager.GetDeviceStatus(Config::c_TVDeviceID, false);
    if (const auto channelName = states.GetValue<const char*>(channelKey))
    {
      onChannelChanged(*channelName);
    }

    if (const auto source = states.GetValue<const char*>(sourceKey))
    {
      onSourceChanged(*source);
    }

    if (const auto power = states.GetValue<bool>(powerKey))
    {
      onPowerChanged(*power);
    }
  }

  void TVModeDetector::Update()
  {
    SmartThingsManager::Get().RefreshDevice(Config::c_TVDeviceID);
  }

  void TVModeDetector::UpdateTVMode()
  {
    if (!m_isTVOn.has_value())
    {
      return;
    }

    const bool shouldTVModeBeOn = *m_isTVOn && m_isChannelNameEmpty && m_isHDMI1;
    if (shouldTVModeBeOn != m_isEnabled)
    {
      SmartThingsManager::Get().SetSwitchValue(Config::c_outputDeviceID, shouldTVModeBeOn);
      m_isEnabled = shouldTVModeBeOn;
    }
  }
}
