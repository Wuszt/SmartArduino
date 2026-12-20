#include "LaMetricBluetoothController.h"
#include "Config.h"
#include "LaMetricUtils.h"

namespace SA
{
  LaMetricBluetoothController::LaMetricBluetoothController()
  {
    const auto onSwitchChanged = [](bool disabled)
    {
      Utils::PutToLaMetric(Config::c_laMetricDeviceBluetooth, disabled ? R"({ "active": false })" : R"({ "active": true })");
    };

    m_listener = SmartThingsManager::Get().RegisterValueChanged<bool>(Config::c_disableLaMetricBluetoothDevice, "switch/switch/value", onSwitchChanged, true);
    ASSERT(m_listener.IsValid());
  }
}
