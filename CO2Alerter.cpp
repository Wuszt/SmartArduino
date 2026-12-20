#include "CO2Alerter.h"
#include "Config.h"

namespace SA
{
  CO2Alerter::CO2Alerter()
  {
    const auto onCO2Changed = [this](int co2)
    {
      UpdateFrame(co2);
    };

    m_listener = SmartThingsManager::Get().RegisterValueChanged<int>(Config::c_co2DetectorDevice, "carbonDioxideMeasurement/carbonDioxide/value", onCO2Changed, true);
    ASSERT(m_listener.IsValid());
  }

  void CO2Alerter::UpdateFrame(int co2)
  {
    constexpr int softCo2Threshold = 750;
    constexpr int hardCo2Threshold = 1000;

    if (co2 > softCo2Threshold)
    {
      LaMetricManager::Frame frame;
      frame.m_text = co2 > hardCo2Threshold ? "LOW O2!" : "LOW 02";
      frame.m_icon = co2 > hardCo2Threshold ? 31830 : 73113;

      if (m_frameHandle)
      {
        LaMetricManager::Get().UpdateFrame(*m_frameHandle, std::move(frame));
      }
      else
      {
        m_frameHandle = LaMetricManager::Get().AddFrame(std::move(frame));
      }
    }
    else if (m_frameHandle)
    {
      LaMetricManager::Get().RemoveFrame(*m_frameHandle);
      m_frameHandle.reset();
    }
  }
}
