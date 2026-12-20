#include "HumidityPlantAlerter.h"
#include "Config.h"

namespace SA
{
  HumidityPlantAlerter::HumidityPlantAlerter()
  {
    const auto onHumidityChanged = [this](float humidity)
    {
      UpdateFrame(humidity);
    };

    m_listener = SmartThingsManager::Get().RegisterValueChanged<float>(Config::c_humidityPlantDevice, "relativeHumidityMeasurement/humidity/value", onHumidityChanged, true);
    ASSERT(m_listener.IsValid());
  }

  void HumidityPlantAlerter::UpdateFrame(float humidity)
  {
    constexpr float humidityThreshold = 5.0f;
    if (humidity < humidityThreshold && !m_frameHandle)
    {
      LaMetricManager::Frame frame;
      frame.m_text = "PODLEJ";
      frame.m_icon = 72618;
      frame.m_duration = 3100;
      m_frameHandle = LaMetricManager::Get().AddFrame(std::move(frame));
    }
    else if (humidity >= humidityThreshold && m_frameHandle)
    {
      LaMetricManager::Get().RemoveFrame(*m_frameHandle);
      m_frameHandle.reset();
    }
  }
}
