#include "LaMetricBrightnessController.h"
#include "Config.h"
#include "LaMetricUtils.h"

namespace SA
{
  LaMetricBrightnessController::LaMetricBrightnessController()
  {
    const auto onSwitchChanged = [](bool manual)
    {
      Utils::PutToLaMetric("device/display", manual ? R"({ "brightness_mode": "manual" })" : R"({ "brightness_mode": "auto" })");
    };

    m_listener = SmartThingsManager::Get().RegisterValueChanged<bool>(Config::c_laMetricAutoBrightnessDevice, "switch/switch/value", onSwitchChanged, true);
    ASSERT(m_listener.IsValid());
  }
}
